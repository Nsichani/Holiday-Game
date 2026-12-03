# Holiday Survival · ENEB 454

A keyboard-controlled survival game for the Terasic DE10-Nano. Choose Halloween, Christmas, Space, or Dr. Wu. The same game runs with an ARM CPU renderer or a physical FPGA rectangle accelerator.

<table>
<tr>
<td align="center"><img src="assets/demo/menu-halloween.png" width="430" alt="Halloween theme menu with a pumpkin and crescent moon"><br>Halloween</td>
<td align="center"><img src="assets/demo/menu-christmas.png" width="430" alt="Christmas theme menu with Santa and snow-covered trees"><br>Christmas</td>
</tr>
<tr>
<td align="center"><img src="assets/demo/menu-space.png" width="430" alt="Space theme menu with an astronaut and a ringed planet"><br>Space</td>
<td align="center"><img src="assets/demo/menu-dr-wu.png" width="430" alt="Dr. Wu theme menu with an FPGA board and lab benches"><br>Dr. Wu</td>
</tr>
</table>

[FPGA gameplay clip · Dr. Wu](assets/demo/fpga-dr-wu.mp4) · [CPU gameplay clip · Space](assets/demo/cpu-space.mp4)

[![Dr. Wu FPGA gameplay, captured from the board](assets/demo/fpga-dr-wu.gif)](assets/demo/fpga-dr-wu.mp4)

## Play on the DE10-Nano

[Lab quick-start, recording, and shutdown checklist](docs/LAB_CHECKLIST.md)

On the project’s Ubuntu VM, open **Holiday Survival (CPU)** or **Holiday Survival (FPGA)** on the desktop. You can also launch from this checkout:

```sh
cd ~/ENEB454_Final/github-main
python3 tools/play_survival.py cpu
python3 tools/play_survival.py fpga
```

The VM sends keyboard input over SSH and plays theme music. The DE10-Nano outputs the game to its HDMI monitor. CPU mode runs on the stock boot. FPGA mode uses the [verified temporary accelerator boot](presentation_assets/DEPLOYMENT.md). For a fresh install, run `hardware/tools/stage_userspace.sh` and give the printed path to the launcher with `--directory`.

**Menu:** Left and Right change the theme, Enter starts, and X or Esc exits. **Game:** WASD and QEZC move and aim, F attacks, and R retries after game over.

[Full controls](docs/CONTROLS.md) · [Audio, recording, and setup](docs/THEME_MENU.md) · [Theme WAVs](assets/audio/)

## FPGA engineering results — physically verified

The optimized interrupt-driven renderer achieved **3.14× faster display-ready frame preparation** on the physical DE10-Nano, reducing median preparation latency by **68.1%**. The benchmark used identical deterministic scenes across four themes and four enemy counts, with 960 timed frames per target and backend.

| Measured interval | CPU median | Optimized FPGA median | CPU time / FPGA time |
|---|---:|---:|---:|
| Logical RGB332 rasterization | 0.176 ms | 0.816 ms | 0.22× |
| Display-ready frame preparation | 2.885 ms | 0.920 ms | **3.14×** |
| Consecutive submissions with display backpressure | 2.878 ms | 16.648 ms | 0.17× |

The FPGA won the display-ready preparation metric in all 16 workload groups. All 48 pixel-validation groups matched the CPU reference, and Linux recorded 3,168 hardware completion interrupts. The new architecture batches drawing commands, writes up to 16 logical pixels per cycle into on-chip block RAM, scales in hardware, and switches display banks at vertical blank.

The display-ready measurement includes command construction, upload and interrupt completion; the prior page-flip wait is measured separately. This is not a claim of 3.14× gameplay FPS. Physical validation passed on the tested unit, but a −6.050 ns reset recovery timing violation remains open.

The original three-theme polling accelerator remains a historical baseline: its separate matched rectangle workload averaged 1.202 ms on CPU and 12.970 ms on FPGA. The original demo recordings use that earlier architecture, not the optimized benchmark image.

- [Final presentation findings](PRESENTATION_FINDINGS.md)
- [Physical benchmark data and validation evidence](experiments/batch/physical/)
- [Display-ready performance chart](presentation_assets/figures/batch_ready_latency.svg)
- [Per-group benchmark statistics](presentation_assets/batch_frame_statistics.csv)
- [Optimized architecture](presentation_assets/OPTIMIZED_ARCHITECTURE.md)
- [Optimized source, build and deployment procedure](experiments/batch/README.md)
- [Optimized Quartus reports](experiments/batch/quartus/)
- [Historical architecture](presentation_assets/ARCHITECTURE.md) · [Historical raw data](presentation_assets/raw) · [Historical Quartus reports](presentation_assets/reports)
