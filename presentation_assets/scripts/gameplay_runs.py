#!/usr/bin/env python3
"""Run seeded instrument-only builds against the physical board."""
import argparse
from pathlib import Path
import subprocess
import time
import re

parser = argparse.ArgumentParser()
parser.add_argument("staging")
parser.add_argument("output", type=Path)
parser.add_argument("--board", default="root@192.168.7.1")
parser.add_argument("--fixed", action="store_true")
args = parser.parse_args()
if not re.fullmatch(r"/home/root/[a-zA-Z0-9._-]+", args.staging):
    parser.error("expected an isolated directory in /home/root")
args.output.mkdir(parents=True, exist_ok=True)
keystrokes = b"wqaffezdsfcfwafdsczff"

for trial in range(1 if args.fixed else 3):
    modes = ("cpu", "fpga") if trial % 2 == 0 else ("fpga", "cpu")
    for theme in ("halloween", "christmas", "space"):
        for mode in modes:
            series = "fixed" if args.fixed else "live"
            name = f"{series}_{theme}_{mode}_{trial}"
            fixed = "ENEB454_FIXED_SCENE=1 " if args.fixed else ""
            remote = (f"cd {args.staging} && ENEB454_RENDERER={mode} "
                      f"{fixed}HALLOWEEN_METRICS_CSV={name}.csv ./game_instrumented {theme}")
            with (args.output / f"{name}.txt").open("wb") as out:
                with subprocess.Popen(["ssh", "-tt", args.board, remote],
                                      stdin=subprocess.PIPE, stdout=out,
                                      stderr=subprocess.STDOUT) as game:
                    if not args.fixed:
                        time.sleep(1)
                        started = time.monotonic()
                        for index, key in enumerate(keystrokes):
                            time.sleep(max(0, started + index * 0.4 - time.monotonic()))
                            game.stdin.write(bytes([key]))
                            game.stdin.flush()
                        time.sleep(0.4)
                        game.stdin.write(b"x")
                        game.stdin.flush()
                    if game.wait(timeout=15):
                        raise RuntimeError(f"{name} failed")
            with (args.output / f"{name}.csv").open("wb") as out:
                subprocess.run(["ssh", args.board, "cat", f"{args.staging}/{name}.csv"],
                               stdout=out, check=True)
            print(name, flush=True)
