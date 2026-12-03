# Verified deployment and recovery

Checkpoint tag `verified-fpga-192ad9f` points to the code used in the successful physical demo. The VM checkpoint is `~/ENEB454_Final/checkpoints/verified-fpga-192ad9f/`. It contains Git source, the board build, both relevant images, and a SHA256 manifest. Run `sha256sum -c SHA256SUMS` in that directory to verify the archive.

| Image | SHA256 |
|---|---|
| Stock `de10-nano.rbf` and its backup | `751acb86ad64a0c5841aed445602a52866219cd833e9241ba8555b5a7e310178` |
| Verified `accelerator-test.rbf` | `36f6301f55a1540e1ea7b8d1621887e5bc865860d7b50babc306e1b7a4a08df3` |

## Launch from the VM

The stable installation on the board is `/home/root/eneb454`. The binaries were copied from the verified board build and SHA256 matched after the copy. On the already approved temporary boot with scanout initialized, use:

```sh
ssh -t root@192.168.7.1 'cd /home/root/eneb454 && ENEB454_RENDERER=fpga ./holiday_fb space'
```

Substitute `halloween` or `christmas`. Use `ENEB454_RENDERER=cpu` for the comparison. The board also supports CPU mode after a standard stock boot. Use WASD and QEZC to move and aim, F to shoot, R to retry after game over, and X to exit. Capture the monitor alongside the SSH terminal so the launch mode and keyboard input are visible.

If reinstalling, stage with `hardware/tools/stage_userspace.sh`. Its printed directory contains the compiled game and support tools. Copy the verified binaries into a new stable directory only after checking the staging build. The original game under `/home/root/final` remains available.

## After a reboot

The stock boot remains the default. To reproduce the temporary accelerator boot, obtain approval for programming and bridge state transitions. Open the FT232 logger at 115200 and interrupt U-Boot. Use the [verified RAM-only command sequence](../docs/FPGA_DEVELOPMENT.md#temporary-hardware-test). These steps use the separately named FAT candidate, verify CRC `bb6d8c72` over exactly `0x215540` bytes, and leave the stock image and persistent environment intact.

After Linux starts, attach VirtualBox USB gadget `1d6b:0104` and check SSH. Confirm the expected framebuffer metadata and then run these commands from the VM:

```sh
ssh root@192.168.7.1 'cd /home/root/eneb454 && ./rect_benchmark probe && ./start_scanout'
```

The probe must report zero readback mismatches. The video frame reader must report the 1024×768 scanout. Start the game in a separate SSH terminal. The timing-refit artifacts are separate from this verified deployment.

For recovery, reset and allow the original U-Boot boot command to run. The stock FAT image and stock backup were verified after the FPGA demo. USB passthrough can require reattachment even after a successful boot. Keep UART capture available to distinguish this from a kernel or FPGA failure.
