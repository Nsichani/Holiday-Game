# ENEB 454 Survival Game

The DE10-Nano game supports Halloween, Christmas, and Space themes. CPU mode runs on the stock board image. The FPGA demo uses a temporary bitstream that was verified on the physical board. It rasterizes rectangles in FPGA logic and presents completed frames through the HDMI framebuffer.

## Run on the board

```sh
gcc -O2 -std=gnu99 src/holiday_fb.c -o holiday_fb -lrt
./holiday_fb halloween
./holiday_fb christmas
./holiday_fb space
```

Use WASD and QEZC to move and aim, F to fire, R to retry at game over, and X to exit.

On the temporarily booted and initialized accelerator image, run `ENEB454_RENDERER=fpga ./holiday_fb space`. The same selector works for the other two themes. See the [board setup and recovery log](docs/FPGA_DEVELOPMENT.md) for staging, scanout initialization, and demo recording.

## Measured results

The matched rectangle workload averaged **1.202 ms on the CPU** and **12.970 ms on the FPGA**, including FPGA command submission and completion polling. Both renderers passed framebuffer readback for every sample. [Matched benchmark](results/matched_rect_summary.md) · [Gameplay runs](results/gameplay_smoke_summary.md)

The [presentation findings](PRESENTATION_FINDINGS.md) summarize the complete board validation, workload scaling, gameplay measurements, and Quartus evidence. The [stable deployment guide](presentation_assets/DEPLOYMENT.md) documents the checkpoint and the repeatable temporary boot.
