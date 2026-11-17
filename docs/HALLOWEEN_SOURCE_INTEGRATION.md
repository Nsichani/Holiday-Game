# Halloween source integration — Nov 17, 2026

The uploaded `halloween(1).c` is now stored unchanged at `src/halloween.c`. Its header explicitly describes it as **reconstructed**, not necessarily identical to the latest tested version on the DE10-Nano. The graphics, green zombies, pistol player, cobblestones, shooting and compact HUD are preserved.

## Optional CPU graphics timing

`experiments/halloween_metrics.c` is the same uploaded game with instrumentation only: the existing `drawScreen()` logs render time and graphics command counts. No game rules, visuals or keyboard controls were intentionally changed.

Build and run from a separate directory on the board, **not by overwriting** `/root/final/halloween.c`:

```sh
gcc -O2 -std=gnu11 -Wall -Wextra experiments/halloween_metrics.c -o halloween_metrics
mkdir -p results
HALLOWEEN_METRICS_CSV=results/cpu_render.csv ./halloween_metrics
```

CSV columns: frame, elapsed_ms, render_wall_ms, box_commands, line_commands, alive_zombies, active_bullets. The wall time includes driver writes and `sync`; it is NOT isolated CPU instruction execution or an FPGA-vs-CPU comparison.

## FPGA graphics

`experiments/graphics_benchmark/rtl/gfx_rect_accel.v` is experimental RTL. **It is not yet attached to a verified Quartus design, synthesized, or demonstrated on the DE10-Nano.** The full test/source bundle in the ChatGPT conversation includes a standalone CPU/FPGA harness that can replay the first frame's original artwork commands, joystick bridge source, and tests. The bundle is separate from this GitHub commit.

A successful CPU/FPGA comparison requires the current Quartus `.qpf/.qsf/.qsys`, generated Avalon address map and latest matching video driver source, then on-board synthesis, testing, and pixel-difference verification. A wired USB controller also needs physical on-board validation. No FPGA performance results or controller hardware test are claimed.

## Preserve the working board

Before copying any experiment to the board:

```sh
cd /root
tar -czf halloween_before_changes.tar.gz final/
sha256sum /root/final/halloween.c
```

The archive remains on the board until explicitly transferred off it. Keep the known working `halloween.c`, `video.ko` and FPGA bitstream unchanged until a validated replacement exists.
