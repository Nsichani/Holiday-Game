# DE10-Nano setup and controls

## Hardware and software

- Terasic DE10-Nano with Linux and the project FPGA video configuration
- HDMI screen / 320 × 240 pixel output
- Working `video.ko` loaded, providing `/dev/video`
- GCC available on the board
- PuTTY serial terminal (the setup used during testing was a COM port; port numbers can change)

## Start the current game on the board

```sh
cd ~/final
ls -l halloween.c video.ko
ls -l /dev/video
gcc halloween.c -o halloween
./halloween
```

If the video device is absent, first check the driver and whether it is loaded:

```sh
lsmod | grep video
```

Load the known working module **only if it is not already loaded** and the board has the correct FPGA design:

```sh
insmod ~/final/video.ko
```

Do not load a second experimental video kernel module against the same hardware at the same time.

## Controls

| Key | Action |
| --- | --- |
| W / A / S / D | Move / aim up, left, down, right |
| Q / E / Z / C | Move / aim diagonally |
| F | Fire |
| R | Retry on Game Over |
| X | Exit |

The current game uses terminal noncanonical input so movement does **not** require Enter. Exiting normally restores the terminal mode.

## Game behavior

- Five lives and brief damage protection
- 12 shots per magazine, 2-second automatic reload
- HUD shows hearts, ammunition, and zombie kills
- Zombies chase player and spawn faster the longer the game runs
- Game Over shows survival time and kill count

## Troubleshooting

- **No HDMI image:** Confirm the FPGA video design, cable, module, and `/dev/video` status before editing game code.
- **Compiler errors:** Build the **main game alone**, not every prototype together.
- **No `/dev/video`:** Check whether `video.ko` matches the running kernel and is loaded.
- **Terminal typing looks strange after an interruption:** Run `stty sane` at the shell prompt.
- **Video trails / flicker:** Preserve the known working double-buffered draw-and-sync path while experimenting.

## Framebuffer findings

The existing driver maps two pixel buffers beginning at `0xC8000000` and `0xC8020000`, with a 512-byte row stride and 8-bit pixel writes. The CPU writes drawing data through the driver; the FPGA video subsystem handles display and buffer switching. A custom FPGA sprite accelerator has **not yet been demonstrated**.
