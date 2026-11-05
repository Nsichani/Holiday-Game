# Graphics upgrade roadmap

The current Halloween game is playable, but its cobblestone background and box-based sprites can make zombies hard to distinguish.

## Near-term visual improvements

1. Replace busy cobblestone with a quieter, darker cemetery or cracked-ground tileset.
2. Separate background, objects, characters, bullets, effects, and HUD into drawing layers.
3. Create consistent sprite assets in a pixel-art editor (e.g., PNG sprite sheets).
4. Convert sprite pixels to the 8-bit palette/framebuffer format the board actually uses.
5. Add walking, firing, damage, and zombie-death animation frames.

## CPU/FPGA responsibilities

**Currently:** ARM runs game logic and sends draw commands through `/dev/video`; framebuffer control/display uses FPGA-connected hardware.

**Stage 1:** Implement sprite/tile rendering in software, measure frame time and frame rate.

**Stage 2:** Reduce per-rectangle writes by introducing batched sprite or framebuffer updates, retaining double buffering.

**Stage 3:** Design and test an FPGA block for sprite fetch, transparency, or compositing; benchmark against the software renderer. Do not claim hardware acceleration until a real FPGA design is built and measured.

## Engineering precautions

- Keep the current `video.ko` and `halloween.c` unchanged during experiments.
- Keep separate driver sources and matching build scripts.
- Never load two drivers claiming the same `/dev/video` device or framebuffer registers.
- Record objective performance measurements before/after any acceleration work.
