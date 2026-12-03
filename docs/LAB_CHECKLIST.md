# Lab checklist

## Pack up safely

1. Press **X** or **Esc** to exit the game. Wait for any capture command to finish, and save any recording.
2. In the Ubuntu VM’s Files app, unmount the DE10-Nano USB storage volume if it is mounted. Keep the board’s USB network connection and power in place for the next step.
3. From the VM, halt the board cleanly:

   ```sh
   ssh -t root@192.168.7.1 'sync && poweroff'
   ```

   SSH will disconnect. If UART is connected, wait for the shutdown or halted message before removing board power. An SSH disconnect alone does not confirm that shutdown has finished. Leave the SD card installed.
4. Once the board is halted, disconnect its power, HDMI, USB OTG networking cable, and FT232 UART cable. Then shut down Ubuntu normally from its system menu before closing VirtualBox or shutting down Windows.

The verified game, bitstreams, and experiment data are checkpointed. The separate timing-constrained Quartus refit takes place on the VM. A VM shutdown ends that in-progress job. The lab demo uses the already verified image and does not depend on the refit.

## Start the lab demo

1. Start the Ubuntu VM. Connect the board’s HDMI, USB OTG networking, UART, and power. The default SD-card boot starts the stock image.
2. In VirtualBox **Devices → USB**, attach the Linux Foundation Multifunction Composite Gadget to Ubuntu. Check SSH from the VM:

   ```sh
   ssh -o ConnectTimeout=5 root@192.168.7.1 'echo Board ready'
   ```

3. Run **Holiday Survival (CPU)** from the VM desktop to verify the monitor, keyboard, and sound. The equivalent terminal commands are:

   ```sh
   cd ~/ENEB454_Final/github-main
   python3 tools/play_survival.py cpu
   ```

4. For **FPGA mode after a power cycle**, obtain approval before programming or changing bridge state, then follow the [verified U-Boot procedure](FPGA_DEVELOPMENT.md#temporary-hardware-test). The accelerator configuration lives in RAM and is cleared by a power cycle. Use the separately staged `accelerator-test.rbf`. After Linux reaches login, reattach the USB gadget if needed, then run:

   ```sh
   ssh root@192.168.7.1 'cd /home/root/eneb454-themes && ./rect_benchmark probe && ./start_scanout'
   cd ~/ENEB454_Final/github-main
   python3 tools/play_survival.py fpga
   ```

   The probe should report zero readback mismatches. If the FPGA boot fails, recover through the unchanged stock boot and use the CPU demo or the verified clips.

Use **Left/Right** to select a theme and **Enter** to start its music and gameplay. Keep the VM terminal focused. Use **WASD/QEZC** to move and aim, **F** to attack, and **X/Esc** to exit.

## Record the demonstration

For a presentation recording, capture the board's HDMI picture and the VM’s audio output. Confirm that the selected theme's music is audible in the recording before filming the full demo. For a silent gameplay clip, keep the game window active and use a second VM terminal:

```sh
cd ~/ENEB454_Final/github-main
python3 tools/capture_survival.py fpga lab-demo.gif --frames 48
```

Use `cpu` for the CPU renderer. Existing [recordings](../assets/demo/) and [presentation findings](../PRESENTATION_FINDINGS.md) are available if lab hardware time is short.
