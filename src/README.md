# Source code

- `holiday_fb.c` is the four-theme game, including the menu, shared drawing primitives, and CPU and FPGA renderer selection.
- `fpga_rect.h` controls the rectangle engine. `fpga_scanout.h` configures which framebuffer HDMI scans out.
- `rect_benchmark.c` compares equivalent physical rectangle workloads on the board.
- `halloween_fb.c` and `halloween.c` are historical game implementations.

See the [launch guide](../docs/THEME_MENU.md) for the current game and the [validation checkpoint](../presentation_assets/DEPLOYMENT.md) for the measured three-theme version.
