# DE10-Nano development log

## December 2, 2026

- The board backup and VM copies of both framebuffer sources are byte-identical. The original board source matches the existing `src/halloween.c`. The board and VM CPU CSV files also match.
- The three CPU themes were previously demonstrated on the board. The board initially had no USB passthrough. After reattachment, SSH confirmed Linux was running with the original boot layout. UART access still required VM device permissions.
- The archived accelerator compiled in Quartus 22.1 Lite. Physical configuration, HDMI, register access, and DMA remain unverified. A previous attempt to boot with the accelerator lost HDMI and USB networking.
- The existing TimeQuest report marks FPGA_CLK1_50 unconstrained. The project has an SDC on disk and lacks an explicit SDC_FILE assignment. Check the SDC reader diagnostics before using that build's timing results.
- The generated integration repurposes the HPS-only debug master and decodes the accelerator at 0xff232000. The legacy video reader retains its own master. The RTL bounds writes to 0x3f000000 through 0x3f2fffff. Verify the physical framebuffer mapping and reserved region on the running board before DMA.

## CPU demonstration

From the repository root, build on the board with `gcc -O2 -std=gnu99 src/holiday_fb.c -o holiday_fb -lrt`. From an interactive terminal run `./holiday_fb halloween`, `./holiday_fb christmas`, or `./holiday_fb space`.

WASD moves and aims, QEZC moves and aims diagonally, F fires, X exits, and R retries from the game-over screen. Set `HALLOWEEN_METRICS_CSV` as described in the source if collecting a new gameplay trace. The archived CSV and summary describe an existing CPU run. Gameplay rate and reciprocal mean render time measure different things.

## Experimental Quartus build

Use the existing Terasic DE10_NANO_SOC_FB project with its legacy generated HDL. Copy `hardware/gfx_rect_accel/gfx_rect_accel.v` into the project's `ip/gfx_rect_accel/`. From the project root, run the repository's `hardware/integrate_fpga.py` using Python 3. It writes the generated HDL integration and adds the RTL assignment to the QSF. The patch records the exact archived source differences. Build with `quartus_sh --flow compile DE10_NANO_SOC_FB`.

## Recovery and temporary test

Keep the working FAT boot file `de10-nano.rbf` and backup `de10-nano-original.rbf` intact. The original is 3,368,700 bytes with CRC32 `f2125b55` and SHA256 `751acb86ad64a0c5841aed445602a52866219cd833e9241ba8555b5a7e310178`. A reset through the unchanged default boot sequence is the recovery route for a temporary test.

Capture the FT232 serial console at 115200 before testing. At U-Boot, inspect the original boot sequence and bridge help. The separate staged `accelerator-test.rbf` should be 2,184,512 bytes (hex `215540`), CRC32 `bb6d8c72`, SHA256 `36f6301f55a1540e1ea7b8d1621887e5bc865860d7b50babc306e1b7a4a08df3`. Obtain explicit approval before programming or changing bridges or bootloader settings. Keep persistent U-Boot settings intact. Capture configuration and boot output to distinguish a configuration failure from a subsequent kernel or driver failure.

## Board baseline and next candidate

- GitHub main was verified at `37a289e438c34b0a43c2842a33c12c76179227ee` after the source archive push. Board GCC rebuilt the archived three-theme CPU source in `/tmp`.
- The framebuffer ioctl returned physical base 0x3f000000, allocation 8294400 bytes, pitch 4096, packed pixels, true color, zero offsets, and 1024x768x32. RGB uses bits 23:16, 15:8 and 7:0. DMA touches only the first 3145728 bytes. The Linux memory map excluded this region.
- Board SHA256 confirmed identical original FAT copies and the staged accelerator. Linux exposed all four bridges and FFT driver resources. The reference FPGA project has no FFT peripherals. Boot behavior with the accelerator remains open.
- UART captured a normal boot through DDR calibration, original FPGA image load, Terasic HDMI setup, device-tree load and Linux login. The VM lost USB gadget passthrough after reboot. UART is armed to interrupt the next autoboot.
- Icarus simulation passed magic, pitch, the lower-right 2x2 write sequence, stalls, byte enables, counters, and rejection of an invalid rectangle and framebuffer base.
- Reopening the existing fit in TimeQuest with the top-level SDC explicitly assigned constrained FPGA_CLK1_50. At slow 100 C it showed +1.961 ns setup, -0.349 ns hold and -8.578 ns recovery slack on that clock. The 130 MHz PLL clock had -1.310 ns setup slack. A refit is running in the separate VM directory `fpga_timing` with `set_global_assignment -name SDC_FILE DE10_NANO_SOC_FB.sdc` added to the QSF.

## Experimental userspace backend and matched workload

CPU rendering remains the default. On a validated accelerator boot, `ENEB454_RENDERER=fpga ./holiday_fb space` selects direct FPGA rectangle writes. The existing line rasterizer sends its individual logical pixels as scaled FPGA rectangles. The same clipping, scale, order and colors apply to all three themes. The backend submits and waits for one rectangle at a time, so MMIO overhead can be substantial.

Build with `gcc -O2 -std=gnu99 src/rect_benchmark.c -o rect_benchmark -lrt`. Run `./rect_benchmark probe` after validating the candidate and framebuffer mapping. Run `./rect_benchmark cpu` and `./rect_benchmark fpga` with the display region idle. Both modes fill the same physical framebuffer region with the same 256 rectangles per sample. FPGA timing includes register writes, polling and counter reads. Framebuffer readback against a software reference occurs outside the timed interval. This isolates rectangle throughput from the original gameplay CSV, which includes logical rendering and scaling. Hardware verification and matched measurements remain pending.

The SSH staging helper `hardware/tools/stage_userspace.sh` builds both binaries in a new board home directory on each run and prints the directory. It leaves the original demonstration files in `/home/root/final` intact. Host compilation and argument checks passed for the new userspace binaries. Their ARM deployment is waiting for the board connection.
