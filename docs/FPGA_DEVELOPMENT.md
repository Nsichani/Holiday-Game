# DE10-Nano development log

## December 2, 2026

- The board backup and VM copies of both framebuffer sources are byte-identical. The original board source matches the existing `src/halloween.c`. The board and VM CPU CSV files also match.
- The three CPU themes were previously demonstrated on the board. The new session could reach neither SSH nor UART. The VirtualBox guest enumerated neither the FT232 nor the USB Ethernet gadget.
- The archived accelerator compiled in Quartus 22.1 Lite. Physical configuration, HDMI, register access, and DMA remain unverified. A previous attempt to boot with the accelerator lost HDMI and USB networking.
- The existing TimeQuest report marks FPGA_CLK1_50 unconstrained. The project has an SDC on disk and lacks an explicit SDC_FILE assignment. Check the SDC reader diagnostics before using that build's timing results.
- The generated integration repurposes the HPS-only debug master and decodes the accelerator at 0xff232000. The legacy video reader retains its own master. The RTL bounds writes to 0x3f000000 through 0x3f2fffff. Verify the physical framebuffer mapping and reserved region on the running board before DMA.

## CPU demonstration

From the repository root, build on the board with `gcc -O2 -std=gnu99 src/holiday_fb.c -o holiday_fb -lrt`. From an interactive terminal run `./holiday_fb halloween`, `./holiday_fb christmas`, or `./holiday_fb space`.

WASD moves and aims, QEZC moves and aims diagonally, F fires, X exits, and R retries from the game-over screen. Set `HALLOWEEN_METRICS_CSV` as described in the source if collecting a new gameplay trace. The archived CSV and summary describe an existing CPU run. Gameplay rate and reciprocal mean render time measure different things.

## Experimental Quartus build

Use the existing Terasic DE10_NANO_SOC_FB project with its legacy generated HDL. Copy `hardware/gfx_rect_accel/gfx_rect_accel.v` into the project's `ip/gfx_rect_accel/`. Apply `hardware/generated-integration.patch` from the project root with `patch -p1` against the pristine generated HDL and settings from the VM backup. The archived Python script documents how the original patch was generated and expects the pre-restriction RTL. Use the patch and archived RTL together. Build with `quartus_sh --flow compile DE10_NANO_SOC_FB`.

## Recovery and temporary test

Keep the working FAT boot file `de10-nano.rbf` and backup `de10-nano-original.rbf` intact. The original is 3,368,700 bytes with CRC32 `f2125b55` and SHA256 `751acb86ad64a0c5841aed445602a52866219cd833e9241ba8555b5a7e310178`. A reset through the unchanged default boot sequence is the recovery route for a temporary test.

Capture the FT232 serial console at 115200 before testing. At U-Boot, inspect the original boot sequence and bridge help. The separate staged `accelerator-test.rbf` should be 2,184,512 bytes (hex `215540`), CRC32 `bb6d8c72`, SHA256 `36f6301f55a1540e1ea7b8d1621887e5bc865860d7b50babc306e1b7a4a08df3`. Obtain explicit approval before programming or changing bridges or bootloader settings. Keep persistent U-Boot settings intact. Capture configuration and boot output to distinguish a configuration failure from a subsequent kernel or driver failure.
