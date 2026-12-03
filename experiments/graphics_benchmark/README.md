# Graphics benchmark and controller — experimental branch

This branch adds proposed FPGA rectangle accelerator RTL plus a Platform Designer component descriptor. It does **not** change or replace the working `halloween.c`, `video.ko`, player/zombie graphics, cobblestone background, or HUD. Those playable sources still reside on the team's DE10-Nano in `/root/final`, not in GitHub.

## Current status (November 17, 2026)

- Existing game (per board handoff): playable through PuTTY keyboard and the DE10 HDMI graphics driver.
- FPGA rectangle accelerator source: added here; **not synthesized, not connected, not measured on board**.
- CPU framebuffer graphics benchmark and gamepad-to-keyboard launcher: available as a separate source ZIP supplied in ChatGPT; they passed CPU/mapping self-tests locally. They are not part of this GitHub commit yet.
- No replacement artwork or fake FPGA benchmark results are included.

## Hardware wiring required

The accelerator provides a word-addressed 32-bit Avalon-MM control slave (11 registers) and a byte-addressed Avalon-MM memory **master** with byte enables. Only connect the master to the memory RAM that the HDMI pixel-buffer controller truly scans, after inspecting the actual `.qsys` and address maps.

| Word | HPS byte offset | Register |
|---|---|---|
| 0 | 0x00 | ID = 0x47584631 |
| 1 | 0x04 | CONTROL write bit 0 START; read bit 1 BUSY, bit 2 DONE |
| 2 | 0x08 | Avalon master framebuffer base |
| 3-7 | 0x0C-0x1C | X, Y, WIDTH, HEIGHT, RGB332 COLOR |
| 8 | 0x20 | STRIDE read-only 512 |
| 9 | 0x24 | CYCLES per rectangle |
| 10 | 0x28 | PIXELS written |

FPGA writes use the hardware Avalon master's *own* address space; it may not equal the HPS Linux physical address `0xC8000000`. Do not invent register bases or overwrite the known-good FPGA image. Test the stand-alone CPU benchmark with the original game stopped, then compare equal scenes and require zero pixel differences before reporting timings.

## Protect original art and game

Before proceeding on board, back up `/root/final` and retrieve the actual Quartus `.qpf`, `.qsf`, `.qsys`, current driver source, and generated address map. Recover and commit the original art from that backup. Keep `main` unchanged until actual DE10 validation.

The team's original controls are WASD (cardinal), QEZC (diagonal), F (shoot), R (retry), X (exit). The separately delivered gamepad bridge sends these same characters through a pseudo-terminal to the **existing** game; it does not alter rendering.
