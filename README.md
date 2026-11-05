# Holiday Survival — ENEB454

A work-in-progress, top-down survival game for the **Terasic DE10-Nano** (Cyclone V FPGA + ARM Linux). The current priority is **Halloween Survival**: survive zombie attacks, shoot enemies, and beat your previous kill count and survival time.

> **Repository status:** The GitHub organization and documentation are being prepared. Much of the tested C code still resides on the DE10-Nano in `/root/final` (`~/final`) and must be copied into the folders described below. Do not treat this repository as a complete working checkout until the board files are uploaded.

## Current gameplay

- Eight-direction movement with **W/A/S/D** and **Q/E/Z/C**, no Enter required
- **F** fires projectiles; multiple bullets can move at once
- 12-round magazine, automatic 2-second reload and ammo indicator
- Zombies spawn from arena edges, chase the player, and are eliminated by bullets
- Five lives, brief invulnerability after damage, zombie kill counter
- Difficulty increases with survival time; Game Over shows kills and time
- **R** retries after Game Over; **X** exits

Halloween mode is the first deliverable. Christmas mode is a future expansion, not part of the current runnable game.

## Repository guide

| Location | What belongs here |
| --- | --- |
| `halloween/halloween.c` | **Main playable Halloween game** (copy the latest tested file from the board) |
| `development/` | Earlier standalone graphics, movement, shooting, zombie, combat and survival tests |
| `drivers/video_original.c` | Backup of the known working Linux video-driver source |
| `drivers/halloween_video.c` | Experimental improved video-driver source; not yet a replacement |
| `docs/DE10_SETUP.md` | Board setup, build, controls, and troubleshooting |
| `docs/FILE_GUIDE.md` | File-by-file map and suggested upload destinations |
| `docs/GRAPHICS_PLAN.md` | CPU/FPGA graphics improvement roadmap |

The existing `LICENSE` remains at the repository root.

## Running on the DE10-Nano

When the working video kernel module is loaded and the source is available:

```sh
cd ~/final
gcc halloween.c -o halloween
./halloween
```

The game talks to `/dev/video`; it is **not a desktop Windows executable**. Your working FPGA design, video-driver module, and HDMI screen must already be configured. See [board setup](docs/DE10_SETUP.md) for details.

## Source-management rules

- Keep **`halloween.c`** as the main tested build; archive experiments separately.
- Commit **C source and documentation**, not compiled ARM binaries or generated kernel objects.
- Preserve the working video driver until a replacement has been tested.
- The graphics-upgrade work is experimental; the current game still uses CPU-issued drawing commands and the existing FPGA framebuffer display path.

## Next milestones

1. Transfer the latest board files to this repository and verify a clean build.
2. Improve zombie/background visibility and sprite artwork.
3. Introduce sprite sheets, transparency, tile-based maps and animation.
4. Evaluate direct framebuffer or batched sprite rendering.
5. Prototype a measurable FPGA graphics acceleration task and compare performance.
6. Finish the Halloween mode before starting Christmas.

## Project notes

The software uses a **320 × 240**, 8-bit framebuffer exposed through the existing `/dev/video` driver. That video driver is a custom lab-style Linux kernel module, not an industry-standard Linux DRM/KMS driver. Professional-style sprites and animations can be adopted incrementally while keeping the current game functional.
