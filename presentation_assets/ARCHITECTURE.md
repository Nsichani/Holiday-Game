# Architecture and code walkthrough

[Optimized batch-renderer architecture and timing boundaries](OPTIMIZED_ARCHITECTURE.md)

[Hardware architecture](figures/architecture.svg) · [Hardware/software data flow](figures/render_data_flow.svg) · [Accelerator state diagram](figures/accelerator_state.svg)

## Rendering and display

The ARM HPS runs Linux, handles keyboard input and timing, updates the simulation, computes line traversal, converts artwork colors and submits ordered primitives. Both backends use the existing game and artwork in `src/holiday_fb.c`.

CPU mode fills a 320×240 logical canvas. The presentation path expands each pixel by three horizontally and copies that row three times into the centered 1024×768 XRGB8888 framebuffer. The CPU renderer benefits from contiguous writes and optimized row copies.

FPGA mode transforms logical bounds into physical coordinates before submitting the rectangle. The FPGA computes row and column offsets, drives each 32-bit pixel and observes waitrequest. The HPS program computes line pixels using the existing Bresenham-style traversal, then submits each expanded point as a separate small rectangle. An application line therefore does not equal one hardware command. The direct physical drawing with strict command ordering preserves brush colors, clipping and occlusion.

The HPS maps the lightweight bridge's physical register page at 0xff232000 using `/dev/mem`. Generated logic decodes the address and translates register transactions at the Avalon-MM boundary. The write master reuses the reference design's HPS-only debug-master route. The 128-bit FPGA-to-HPS AXI path goes to the HPS DDR3 controller. The accelerator emits a single 32-bit pixel with four active byte enables per accepted transaction. The existing video reader is a separate 128-bit burst-read master on the same FPGA-to-HPS interconnect.

The rendering region is 3 MiB at 0x3f000000. The FPGA is bounded to 1024×768 at pitch 4096. The buffered presentation region begins at 0x3f300000 and also occupies 3 MiB. Linux exposes both within the validated framebuffer allocation. The video frame reader sends pixels through the reference video timing pipeline to the ADV7513 and monitor. The game selects the second buffer for scanout in FPGA mode and copies each completed image from the drawing region. This hides partially rendered images and eliminated the observed full-screen flashing. The copy costs bandwidth and can still overlap scanout. Normal exit restores the primary scanout address.

## Register map

| Byte offset | Name | Use |
|---:|---|---|
| 0x00 | ID | Read 0x47584631 |
| 0x04 | Command/status | Write bit 0 to start. Read bit 1 for busy and bit 2 for done |
| 0x08 | Framebuffer | Base must equal 0x3f000000 |
| 0x0c, 0x10 | X, Y | Physical origin |
| 0x14, 0x18 | Width, height | Dimensions in pixels |
| 0x1c | Pixel | XRGB8888 color |
| 0x20 | Pitch | Read fixed 4096 |
| 0x24 | Cycles | Busy fabric cycles, including backpressure |
| 0x28 | Pixels | Accepted pixel writes |

The idle state accepts parameter writes. A start command clears counters and checks the base, nonempty dimensions and bounds using subtraction to avoid overflow. While busy, the address is base + row × 4096 + column × 4. The engine holds address and data while waitrequest is high and increments the busy cycle counter. An accepted write advances X or wraps and advances Y. The last accepted pixel clears busy and sets done. An invalid rectangle completes with zero pixel writes.

## Excerpts to present

Links are pinned to the verified checkpoint so line references identify the actual board build.

1. **C clipping, scaling, and backend selection.** `fb_box` clamps logical bounds, then selects the logical canvas or a physical FPGA command. [holiday_fb.c lines 168–192](https://github.com/Nsichani/ENEB454/blob/192ad9f1194702e0d3e902caa157f48399067497/src/holiday_fb.c#L168-L192)
2. **C ordered MMIO submission.** Five parameter stores and one start store precede a status polling loop and pixel-count check. [fpga_rect.h lines 56–82](https://github.com/Nsichani/ENEB454/blob/192ad9f1194702e0d3e902caa157f48399067497/src/fpga_rect.h#L56-L82)
3. **C buffered presentation.** This copy is the measured cost of preventing the HDMI reader from showing incomplete FPGA renders. [holiday_fb.c lines 216–243](https://github.com/Nsichani/ENEB454/blob/192ad9f1194702e0d3e902caa157f48399067497/src/holiday_fb.c#L216-L243)
4. **Verilog pixel address and four byte enables.** [gfx_rect_accel.v lines 13–23](https://github.com/Nsichani/ENEB454/blob/192ad9f1194702e0d3e902caa157f48399067497/hardware/gfx_rect_accel/gfx_rect_accel.v#L13-L23)
5. **Verilog validation and handshake.** [gfx_rect_accel.v lines 47–73](https://github.com/Nsichani/ENEB454/blob/192ad9f1194702e0d3e902caa157f48399067497/hardware/gfx_rect_accel/gfx_rect_accel.v#L47-L73)
6. **Generated integration and preserved video route.** In the generated `soc_system/synthesis/soc_system.v`, lines 638–677 implement the accelerator register decode and connect its master. Lines 785–802 retain the video read interface and hook the pixel writer to the memory interconnect. The [tracked integration patch](../hardware/generated-integration.patch) reproduces these changes on the legacy Terasic reference source.

## Diagnosing deployment

The original failure combined an unobserved FPGA load and disappearing HDMI and USB connections. We established a serial baseline and protected the original FAT files. With the separately staged image in RAM, we checked size and CRC, disabled bridges in U-Boot, programmed the candidate, enabled bridges, and read the accelerator ID. A 4×2 rectangle write then returned eight correct DDR pixels. This located the remaining problem downstream of successful programming and DMA.

The stock HDMI application failed at the ADV7513 I²C read and skipped framebuffer device-tree creation. We restored that metadata in a RAM-only FDT, booted the existing Linux kernel and brought up the reference video frame reader from userspace. The USB gadget started but needed to be reattached to the VM after reboot. The temporary Linux command line requested module blacklists. Linux still listed the FFT module, so module suppression and its effect were not established. Linux did reach multi-user mode and framebuffer readback worked. HDMI output was subsequently confirmed on the physical monitor.
