#!/usr/bin/env python3
"""Run the DE10-Nano game in an SSH terminal with optional VM-side music."""
import argparse
from array import array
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

from theme_music import SONGS, render_loop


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
        temporary = Path(folder) / (theme + ".wav")
        bundled = Path(__file__).resolve().parents[1] / "assets" / "audio" / temporary.name
        if theme == "dr-wu" and lab_audio and copy_lab_loop(lab_audio, temporary):
            path = temporary
        elif bundled.is_file():
            path = bundled
        else:
            render_loop(theme, temporary)
            path = temporary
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
    parser.add_argument("renderer", choices=("cpu", "fpga", "fpga-batch"))
    parser.add_argument("--host", default="root@192.168.7.1")
    parser.add_argument("--directory", default="/home/root/eneb454-themes")
    parser.add_argument("--mute", action="store_true")
    parser.add_argument("--lab-audio", type=Path, help="Optional lab ZIP or mono PCM WAV for Dr. Wu")
    args = parser.parse_args()
    lab_audio = args.lab_audio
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
