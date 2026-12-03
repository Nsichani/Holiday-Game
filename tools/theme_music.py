#!/usr/bin/env python3
"""Editable four-theme score and WAV exporter for Holiday Survival."""
import argparse
from array import array
import math
from pathlib import Path
import sys
import wave

RATE = 22050

# Tempo is quarter notes/minute. Each (MIDI pitch, duration) is in eighth
# notes. Use None for a rest. Bass pitches change every eight eighth notes.
SONGS = {
    "halloween": (
        88, "organ",
        ((57, 3), (None, 1), (63, 2), (60, 2),
         (56, 3), (None, 1), (60, 2), (59, 2),
         (55, 3), (58, 1), (61, 2), (58, 2),
         (56, 2), (52, 2), (56, 2), (None, 2),
         (57, 4), (64, 2), (63, 2),
         (60, 3), (None, 1), (56, 2), (57, 2)),
        (33, 29, 31, 28, 33, 28),
    ),
    "christmas": (
        116, "bells",
        ((64, 2), (64, 2), (64, 4), (64, 2), (64, 2), (64, 4),
         (64, 2), (67, 2), (60, 3), (62, 1), (64, 8),
         (65, 2), (65, 2), (65, 3), (65, 1), (65, 2),
         (64, 2), (64, 2), (64, 1), (64, 1), (64, 2),
         (62, 2), (62, 2), (64, 2), (62, 4), (67, 4),
         (64, 2), (64, 2), (64, 4), (64, 2), (64, 2), (64, 4),
         (64, 2), (67, 2), (60, 3), (62, 1), (64, 8),
         (65, 2), (65, 2), (65, 3), (65, 1), (65, 2),
         (64, 2), (64, 2), (64, 1), (64, 1), (67, 2),
         (67, 2), (65, 2), (62, 2), (60, 8)),
        (48, 48, 48, 48, 53, 48, 55, 55, 48, 48, 48, 48, 53, 48, 55, 48),
    ),
    "space": (
        94, "synth",
        ((60, 1), (67, 1), (72, 1), (76, 1), (74, 2), (67, 1), (None, 1),
         (57, 1), (64, 1), (69, 1), (72, 1), (71, 2), (64, 1), (None, 1),
         (55, 1), (62, 1), (67, 1), (71, 1), (74, 2), (72, 1), (None, 1),
         (57, 2), (69, 1), (76, 1), (79, 2), (76, 2),
         (60, 2), (72, 2), (79, 2), (81, 2),
         (76, 2), (74, 2), (67, 2), (None, 2)),
        (36, 33, 31, 33, 36, 31),
    ),
    "dr-wu": (
        104, "keys",
        ((60, 1), (64, 1), (67, 2), (69, 1), (67, 1), (64, 2),
         (62, 1), (65, 1), (69, 2), (67, 1), (65, 1), (62, 2),
         (64, 1), (67, 1), (71, 2), (72, 1), (71, 1), (67, 2),
         (65, 2), (64, 1), (62, 1), (60, 3), (None, 1),
         (67, 1), (69, 1), (72, 2), (74, 1), (72, 1), (69, 2),
         (67, 2), (64, 1), (62, 1), (60, 3), (None, 1)),
        (48, 50, 52, 53, 55, 48),
    ),
}

# Each voice has an attack, decay, and (frequency multiplier, gain) partials.
VOICES = {
    "organ": (.025, .20, ((1, 1), (2, .24), (3, .13))),
    "bells": (.005, 3.0, ((1, 1), (2, .25), (3.02, .20), (4.16, .12))),
    "synth": (.045, .45, ((1, 1), (1.006, .35), (2, .16))),
    "keys": (.006, 3.4, ((1, 1), (2, .38), (3, .14))),
}


def add_note(track, start, length, note, voice, gain):
    if note is None:
        return
    attack, decay, partials = VOICES[voice]
    omega = math.tau * 440 * 2 ** ((note - 69) / 12) / RATE
    release = max(1, min(round(.045 * RATE), length // 3))
    attack_samples = max(1, round(attack * RATE))
    for i in range(length):
        envelope = min(1, i / attack_samples, (length - 1 - i) / release)
        tone = sum(level * math.sin(omega * multiple * i) for multiple, level in partials)
        track[start + i] += gain * envelope * math.exp(-decay * i / RATE) * tone


def render_loop(theme, path):
    tempo, voice, melody, bass = SONGS[theme]
    slot = round(RATE * 30 / tempo)
    track = array("f", [0]) * (slot * sum(duration for _, duration in melody))
    start = 0
    for note, slots in melody:
        length = slots * slot
        add_note(track, start, length, note, voice, .66)
        start += length
    for bar, root in enumerate(bass):
        start = bar * 8 * slot
        if theme in ("christmas", "dr-wu"):
            for beat, pitch in ((0, root), (3, root + 7), (4, root + 12), (6, root + 7)):
                add_note(track, start + beat * slot, min(slot, len(track) - start - beat * slot),
                         pitch, "keys", .27)
        elif start < len(track):
            add_note(track, start, min(8 * slot, len(track) - start), root, voice, .40)

    if theme == "space":
        direct = track[:]
        delay = round(.24 * RATE)
        for i, sample in enumerate(direct):
            track[i] = sample + .32 * direct[i - delay] + .14 * direct[i - 2 * delay]
    peak = max(map(abs, track))
    samples = array("h", (int(sample * 5800 / peak) for sample in track))
    if sys.byteorder != "little":
        samples.byteswap()
    with wave.open(str(path), "wb") as audio:
        audio.setparams((1, 2, RATE, len(samples), "NONE", "not compressed"))
        audio.writeframes(samples.tobytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="Directory for the four WAV files")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    for theme in SONGS:
        path = args.output / (theme + ".wav")
        render_loop(theme, path)
        print(path)


if __name__ == "__main__":
    main()
