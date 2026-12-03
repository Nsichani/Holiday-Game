#!/usr/bin/env python3
"""Capture a visible DE10-Nano game frame (PNG) or a short framebuffer clip (GIF)."""
import argparse
from pathlib import Path
import shlex
import subprocess
import time

from PIL import Image


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("renderer", choices=("cpu", "fpga"))
    parser.add_argument("output", type=Path)
    parser.add_argument("--host", default="root@192.168.7.1")
    parser.add_argument("--directory", default="/home/root/eneb454-themes")
    parser.add_argument("--frames", type=int, default=30, help="GIF frames (1–120)")
    args = parser.parse_args()
    suffix = args.output.suffix.lower()
    if suffix not in (".png", ".gif") or not 1 <= args.frames <= 120:
        parser.error("choose a PNG or GIF filename with 1–120 frames")
    count = 1 if suffix == ".png" else args.frames
    remote = f"cd {shlex.quote(args.directory)} && ./capture_framebuffer {args.renderer} {count}"
    palette = []
    for rgb332 in range(256):
        palette.extend(((rgb332 >> 5) * 255 // 7, ((rgb332 >> 2) & 7) * 255 // 7,
                        (rgb332 & 3) * 255 // 3))
    frames, times = [], []
    nearest = getattr(Image, "Resampling", Image).NEAREST
    with subprocess.Popen(["ssh", "-o", "BatchMode=yes", "--", args.host, remote],
                          stdout=subprocess.PIPE) as connection:
        for _ in range(count):
            raw = connection.stdout.read(320 * 240)
            if len(raw) != 320 * 240:
                raise SystemExit("Short framebuffer read. Check the board capture tool and game.")
            frame = Image.frombytes("P", (320, 240), raw)
            frame.putpalette(palette)
            times.append(time.monotonic())
            frames.append(frame.resize((960, 720) if suffix == ".png" else (640, 480), nearest))
        if connection.wait():
            raise SystemExit("Board capture failed")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    if suffix == ".png":
        frames[0].save(args.output)
    else:
        delays = [max(40, round((end - start) * 1000))
                  for start, end in zip(times, times[1:])]
        delays.append(delays[-1] if delays else 150)
        frames[0].save(args.output, save_all=True, append_images=frames[1:],
                       duration=delays, loop=0, optimize=True, disposal=1)
    print(f"Saved {args.output}")


if __name__ == "__main__":
    main()
