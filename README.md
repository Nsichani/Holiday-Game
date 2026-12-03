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

## FPGA engineering results

The original three-theme checkpoint’s matched rectangle workload averaged **1.202 ms on CPU** and **12.970 ms on FPGA**. The CPU was **10.79× faster** in that experiment. The FPGA still produced correct pixels on the physical board. We measured the cost of single-pixel writes, MMIO polling, and buffered presentation separately.

[Presentation findings](PRESENTATION_FINDINGS.md) · [Architecture and register map](presentation_assets/ARCHITECTURE.md) · [Raw data](presentation_assets/raw) · [Quartus reports](presentation_assets/reports)
