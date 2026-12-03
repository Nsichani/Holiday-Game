#!/usr/bin/env python3
"""Run the DE10-Nano game in an SSH terminal with optional VM-side music."""
import argparse
from array import array
import math
import io
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import tempfile
import threading
import wave
import zipfile

# MIDI pitches, one eighth-note slot per value. None is a rest.
SONGS = {
    "halloween": (156, (45,45,52,51,45,None,48,47,43,43,50,49,43,None,44,None), (33,31)),
    "christmas": (212, (64,64,64,None,64,64,64,None,64,67,60,62,64,None,None,None,
                        65,65,65,65,65,64,64,64,64,62,62,64,62,None,67,None), (48,48,53,55)),
    "space": (128, (60,67,72,74,72,67,62,69,59,66,71,74,71,66,62,67), (36,35)),
    "dr-wu": (188, (60,64,67,69,67,None,64,62,65,69,72,69,67,64,62,60), (48,53)),
}


def render_loop(theme, path):
    tempo, melody, bass = SONGS[theme]
    rate = 22050
    length = round(rate * 60 / tempo)
    samples = array("h")
    for index, note in enumerate(melody):
        root = bass[index * len(bass) // len(melody)]
        low = math.tau * 440 * 2 ** ((root - 69) / 12) / rate
        high = 0 if note is None else math.tau * 440 * 2 ** ((note - 69) / 12) / rate
        for i in range(length):
            progress = i / length
            fade = min(1, progress * 17, (1 - progress) * 7)
            lead = 0 if note is None else (math.sin(high*i) + .24*math.sin(2*high*i))
            bed = math.sin(low*i) + .19 * math.sin(2*low*i)
            samples.append(int(fade * (1850 * lead * (1 - .48*progress) + 790 * bed)))
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(path), "wb") as audio:
        audio.setparams((1, 2, rate, len(samples), "NONE", "not compressed"))
        audio.writeframes(samples.tobytes())


def copy_lab_loop(source, destination):
    """Read the lab's mono piano WAV, trim quiet tails, and fade the seam."""
    try:
        if source.suffix.lower() == ".zip":
            with zipfile.ZipFile(source) as package:
                member = next(name for name in package.namelist()
                              if name.endswith("/part6/piano.wav"))
                if package.getinfo(member).file_size > 10_000_000:
                    return False
                material = io.BytesIO(package.read(member))
        else:
            material = str(source)
        with wave.open(material, "rb") as audio:
            rate = audio.getframerate()
            if audio.getnchannels() != 1 or audio.getsampwidth() != 2:
                return False
            samples = array("h", audio.readframes(min(audio.getnframes(), rate * 30)))
    except (OSError, EOFError, wave.Error, zipfile.BadZipFile, StopIteration):
        return False
    if sys.byteorder != "little":
        samples.byteswap()
    peak = max(map(abs, samples), default=0)
    if not peak:
        return False
    threshold = min(peak, max(16, peak // 60))
    first = next(i for i, sample in enumerate(samples) if abs(sample) >= threshold)
    last = len(samples) - next(i for i, sample in enumerate(reversed(samples))
                               if abs(sample) >= threshold)
    samples = samples[max(0, first-rate//40):last+rate//25]
    edge = max(1, rate // 25)
    for i, sample in enumerate(samples):
        gain = min(1, i / edge, (len(samples)-1-i) / edge)
        samples[i] = int(sample * gain * 5500 / peak)
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(destination), "wb") as audio:
        audio.setparams((1, 2, rate, len(samples), "NONE", "not compressed"))
        audio.writeframes(samples.tobytes())
    return True


def play_music(theme, stopped, lab_audio):
    players = [command for command in ("paplay", "aplay") if shutil.which(command)]
    if not players:
        return
    with tempfile.TemporaryDirectory(prefix="eneb454-music-") as folder:
        path = Path(folder) / (theme + ".wav")
        if theme != "dr-wu" or not lab_audio or not copy_lab_loop(lab_audio, path):
            render_loop(theme, path)
        for command in players:
            while not stopped.is_set():
                try:
                    player = subprocess.Popen([command, str(path)], stdin=subprocess.DEVNULL,
                                              stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                except OSError:
                    break
                while player.poll() is None:
                    if stopped.wait(.1):
                        try:
                            player.terminate()
                        except ProcessLookupError:
                            pass
                        try:
                            player.wait(timeout=1)
                        except subprocess.TimeoutExpired:
                            player.kill()
                            player.wait()
                        return
                if player.returncode:
                    break


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", choices=("cpu", "fpga"))
    parser.add_argument("--host", default="root@192.168.7.1")
    parser.add_argument("--directory", default="/home/root/eneb454-themes")
    parser.add_argument("--mute", action="store_true")
    parser.add_argument("--lab-audio", type=Path, help="Optional lab ZIP or mono PCM WAV for Dr. Wu")
    args = parser.parse_args()
    lab_audio = args.lab_audio or next(iter(sorted(
        (Path.home() / "Downloads").glob("454_26_Audio-*.zip"), reverse=True)), None)
    remote = f"cd {shlex.quote(args.directory)} && ENEB454_RENDERER={args.renderer} ./holiday_fb"
    stopped = threading.Event()
    music = None
    game = subprocess.Popen(["ssh", "-tt", "--", args.host, remote], stdout=subprocess.PIPE)
    try:
        partial = b""
        while True:
            chunk = os.read(game.stdout.fileno(), 4096)
            if not chunk:
                break
            sys.stdout.buffer.write(chunk)
            sys.stdout.buffer.flush()
            if args.mute or music:
                continue
            lines = (partial + chunk).split(b"\n")
            partial = lines.pop()[-128:]
            for line in lines:
                marker = b"Music theme: "
                if not line.startswith(marker):
                    continue
                theme = line[len(marker):].strip().decode(errors="replace")
                if theme in SONGS:
                    music = threading.Thread(target=play_music, args=(theme, stopped, lab_audio), daemon=True)
                    music.start()
                    break
        return game.wait()
    finally:
        stopped.set()
        if music:
            music.join(timeout=2)
        if game.poll() is None:
            game.terminate()
            game.wait()


if __name__ == "__main__":
    sys.exit(main())
