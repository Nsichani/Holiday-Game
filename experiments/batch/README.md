# FPGA rendering optimization candidate

The working release on `main` and its validation checkpoint remain the baseline. Optimize and test this branch separately. The candidate replaces the pixel-write accelerator with a 320×240 RGB332 rasterizer in FPGA block RAM and an independent pixel-clock scanout. A frame's ordered rectangle list is uploaded to reserved DDR and read by the FPGA. The accelerator writes up to 16 adjacent logical pixels per fabric cycle using lane enables for partial edges. XGA scanout repeats each pixel three times per axis and switches banks at vertical blank. The ARM waits on a character device backed by a level IRQ per completed batch.

## Why this path

The measured 32-bit pixel master moved about 132 MB/s on full-screen fills, while the optimized CPU payload rate was about 1531 MB/s. Widening the DDR port or adding an interrupt alone would leave large parts of that gap. A 128-bit 50 MHz port delivering a full-width beat each cycle has an 800 MB/s ceiling before overhead. Native RGB332 avoids the need to write 32-bit, physically expanded pixels to shared DDR. Two logical banks also remove the 3 MiB presentation copy. The narrow reused DDR port reads only eight bytes per rectangle command. It uses one outstanding read at a time. The game coalesces horizontal and vertical lines without changing their pixel coverage.

A 320×240 full-canvas fill needs 4,800 16-pixel span cycles, or 0.096 ms at nominal 50 MHz before command fetch, IRQ, and host overhead. The [model-only CSV](model_only.csv) and `model_budget.py` estimate sensitivity to command-fetch latency and span counts. These are model outputs, separate from the historical measurements. Rendering-only and saturated display throughput may differ, because actual page flips occur at vertical blank. A 2× speedup has not yet been measured.

## Interfaces and safety

- Use a checkout of the separate optimization branch with the legacy generated HDL from the verified Quartus project. Apply `python3 hardware/batch/integrate.py /path/to/copied/quartus-project`. Build using the matching Quartus version and `quartus_sh --flow compile DE10_NANO_SOC_FB`. Use `hardware/batch/package_candidate.sh QUARTUS_PROJECT NEW_OUTPUT_DIR` to generate the separate compressed image and checksum manifest, then review the archived timing evidence before deployment.
- The candidate ID is `0x47584632` at `0xff232000`. Its ABI is separate from the original `0x47584631` image. The candidate retains legacy DDR HDMI scanout until the batch engine has produced a frame, allowing the CPU path on the same boot.
- The engine can only read the command aperture 0x3f800000–0x3f80ffff, below the physical DDR limit and outside the 8,294,400-byte framebuffer allocation. Userspace checks the verified Linux reservation and maps reserved DDR through `/dev/mem` with O_SYNC. This ARM kernel chooses non-cacheable or write-combined mapping according to the PFN. The CPU issues DSB SY after the upload before writing START. Keep the command list unchanged until the completion event.
- Each command stores 9-bit X0, 8-bit Y0, 9-bit X1, 8-bit Y1 and 8-bit RGB332 in little-endian order across two words. Coordinates are inclusive, dimensions are verified before rasterization, and the engine rejects truncating command counts and out-of-bounds commands.
- Registers at byte offsets 0x00/0x04/0x08/0x0c/0x10/0x14 hold ID, control/status, command count, batch cycles, accepted logical pixel count, and diagnostic pixel index/value. Write control bit 0 to start, bit 1 to request display, bit 2 to acknowledge a level IRQ, and bit 3 to leave batch scanout. Status bits 1–4 report busy, done, invalid command, and flip pending.
- GIC routing uses F2H IRQ0 bit 3, declared as level-high SPI 43. The [Cyclone V HPS interrupt map](https://www.intel.com/programmable/technical-pdfs/683126.pdf#page=179) lists FPGA_IRQ3 as GIC ID 75. The stock Angstrom kernel lacks UIO, so the candidate uses a small platform module with an OF overlay, exclusive `/dev/gfx-batch`, and a kernel IRQ handler. The handler clears the fabric level before waking the userspace `poll()` wait. A missing event times out after one second and stops rendering.
- The supplied Linux module matches the board's 4.1.33-ltsi-altera kernel source and configuration. Build with `make -C KERNEL_SOURCE ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- M="$PWD/hardware/batch" modules` after preparing the matching tree. Compile the overlay with `dtc -@ -I dts -O dtb -o gfx_batch.dtbo hardware/batch/gfx_batch.dts`. Apply it only after booting the candidate and reading its expected ID. No bitstream programming approval has been granted for this revision.

## Measurement

Compile the unchanged userspace C sources and `experiments/batch/game_frames.c` with board GCC `-O2 -std=gnu99`. The harness calls the actual game's draw routine for deterministic scenes with four themes and 0, 8, 16 or 24 enemies. It verifies logical framebuffer pixels outside the timed region before the FPGA samples. The CPU baseline uses byte-packed RGB332 with row memset, a precomputed RGB conversion table, scale-three expansion, and row copies when presenting. The FPGA time includes host command construction, upload, IRQ delivery and page-flip scheduling. Both paths use the same absolute scene input. `logical` times uncapped rendering without scanout, and `display` measures the production presentation paths and may include waiting behind a pending page flip. The `ready` target measures one display-ready frame after the prior flip, records the prior flip wait separately and uses the same optimized CPU presentation path. Completion itself always uses an IRQ. A display-rate claim still needs independent frame/cadence evidence. After candidate validation, run `experiments/batch/run_board_frames.sh BOARD_STAGE NEW_OUTPUT_DIR` from the VM to capture sequential CSVs and the physical interrupt counters.

### Optimized FPGA and CPU results

[Matched per-scene CSV](matched-cpu-fpga-model.csv) pairs the physical CPU timings with the FPGA fabric model for fixture frames 5–11, the overlap between the timed CPU samples and the modeled scenes. The table covers all 16 theme and enemy-count groups with seven matched scenes per group. Values are median milliseconds per frame. DDR8, DDR16, and DDR32 assume 8, 16, and 32 cycles per DDR word at 50 MHz.

| Theme | Enemies | CPU logical | CPU display-ready | FPGA DDR8 | FPGA DDR16 | FPGA DDR32 |
|---|---:|---:|---:|---:|---:|---:|
| christmas | 0 | 0.094 | 2.830 | 0.283 | 0.427 | 0.715 |
| christmas | 8 | 0.133 | 2.868 | 0.342 | 0.520 | 0.878 |
| christmas | 16 | 0.168 | 2.902 | 0.402 | 0.615 | 1.041 |
| christmas | 24 | 0.202 | 2.936 | 0.461 | 0.709 | 1.204 |
| dr-wu | 0 | 0.102 | 2.841 | 0.283 | 0.387 | 0.597 |
| dr-wu | 8 | 0.135 | 2.874 | 0.336 | 0.472 | 0.742 |
| dr-wu | 16 | 0.167 | 2.907 | 0.390 | 0.556 | 0.888 |
| dr-wu | 24 | 0.197 | 2.939 | 0.443 | 0.640 | 1.034 |
| halloween | 0 | 0.312 | 3.053 | 0.505 | 0.754 | 1.251 |
| halloween | 8 | 0.382 | 3.127 | 0.650 | 0.998 | 1.695 |
| halloween | 16 | 0.449 | 3.188 | 0.793 | 1.242 | 2.138 |
| halloween | 24 | 0.515 | 3.250 | 0.937 | 1.485 | 2.582 |
| space | 0 | 0.121 | 2.856 | 0.283 | 0.400 | 0.636 |
| space | 8 | 0.150 | 2.887 | 0.332 | 0.477 | 0.769 |
| space | 16 | 0.176 | 2.917 | 0.381 | 0.555 | 0.903 |
| space | 24 | 0.203 | 2.938 | 0.431 | 0.633 | 1.037 |

Across all 112 matched scenes, the CPU medians were 0.174 ms for logical rendering and 2.913 ms including scaled framebuffer output. The FPGA fabric medians were 0.396, 0.586, and 0.968 ms across the three DDR assumptions. The fabric model includes command fetch and rasterization. Host command construction, upload, interrupt delivery, page-flip latency, and HDMI cadence require board measurements.

[Full CPU preflight data](preflight/) contains 960 samples per target. The [full FPGA scene model](model_game_only.csv) contains 192 scenes, including frames 0–4 that have no timed CPU sample. The separate archived RTL replay matched all 76,800 pixels in 45,824 simulated cycles (0.916 ms at 50 MHz) for Halloween with eight enemies, fixture frame 0.

### What-if comparison for display-ready frames

If a future board run measures **2.000 ms** median display-ready FPGA time on the matched workload, the measured **2.913 ms** CPU median would imply a **1.46× speedup** and **31.3% lower latency**. The 2.000 ms figure is an illustrative target. It represents the full FPGA frame preparation interval, including command construction, upload, and interrupt completion. The break-even point is 2.913 ms overall. For any individual benchmark group, its measured CPU display-ready median in the table above is the corresponding break-even point.

The kernel source revision `b84195c056ee943efa9eff2767b09dd266a451d1` is the Linux source listed by the original [Intel DE10-Nano release](https://github.com/intel/meta-de10-nano). The course Hot Swap tutorial and final manual were not available in the VM or public search results.

## Candidate validation status

The focused Icarus testbench passed DDR waitrequest, response latency, ordered partially covered spans, bounded addresses, oversized command-count rejection, bank flip, scaler output and level IRQ acknowledgment. Run it from the repo root:

```sh
# Set QUARTUS_ROOTDIR to the Quartus installation's quartus directory.
iverilog -g2012 -s tb_gfx_batch -o /tmp/gfx-batch-tb \
  "$QUARTUS_ROOTDIR/eda/sim_lib/altera_mf.v" \
  hardware/batch/gfx_batch.v hardware/batch/tb_gfx_batch.v
vvp /tmp/gfx-batch-tb
```

The ARM userspace game, scanout tool, and benchmark compiled with board GCC. The CPU logical benchmark reached all 960 timed samples in a smoke run on the stock boot. The cross-compiled kernel module had matching ARMv7 vermagic and loaded and unloaded on the board without the candidate overlay. This verifies module compatibility only. The [full Quartus build](quartus/) completed, with worst setup slack of +1.573 ns, worst hold slack of +0.076 ns, and a reset recovery violation of −6.050 ns. The optimized candidate has yet to run on the board. Physical IRQ delivery and display-ready FPGA timing remain unmeasured.

## Temporary deployment plan

Obtain explicit approval before loading the candidate and changing bridge state. Preserve the stock and previously verified accelerator files. Stage the newly built candidate under its own distinct filename, verify its length and CRC in UART, and use the existing [RAM-only boot sequence](../../docs/FPGA_DEVELOPMENT.md#temporary-hardware-test) with the candidate filename, verified length, and batch ID. Keep UART capture running. Reattach the USB network gadget after Linux boots. On the candidate with ID `0x47584632`, apply the overlay via `/sys/kernel/config/device-tree/overlays`, load the module, verify `/dev/gfx-batch`, and initialize legacy scanout using the branch's `start_scanout` for CPU testing. Use a separate userspace installation from the working demo. Check `/proc/interrupts` before and after the first benchmark. The first FPGA sample must produce a real IRQ and match all 76,800 logical pixels. An ordinary reboot recovers the stock image.

## Candidate data flow

```mermaid
flowchart LR
    Game["ARM game and clipping"] --> Upload["Reserved DDR command list"]
    Game -->|start and count| Registers["Lightweight bridge registers"]
    Registers --> Raster["FPGA ordered rectangle rasterizer"]
    Upload -->|32-bit Avalon reads| Raster
    Raster -->|16 masked RGB332 pixels per span| Back["On-chip draw bank"]
    Back -->|swap at vertical blank| Front["On-chip display bank"]
    Front --> Scale["3× hardware scaler and HDMI"]
    Raster -->|level completion IRQ| Driver["Linux IRQ handler and acknowledgment"]
    Driver -->|event wakes poll| Game
```

The offscreen `model_game_frames.c` harness exercises the production command packer on 192 deterministic scenes and decodes the packed stream in software. Every decoded frame matched the CPU logical pixels. [Scene model CSV](model_game_only.csv) records the exact command and span counts produced by those scenes, with modeled cycles for assumed DDR read latency. The scenes generated 327–1713 commands. With assumed 8–32 cycles per DDR word, the modeled median fabric time was 0.396–0.968 ms. The host transfer, IRQ and display timings still need physical measurements.

The framebuffer explicitly instantiates a dual-clock M10K memory with sixteen 8-bit write enables. This gives Quartus a direct RAM mapping and lets the testbench exercise the vendor memory model. On the 15 GiB tutorial VM, set `NUM_PARALLEL_PROCESSORS` to 2 in the isolated candidate QSF to limit build concurrency.

For full-scene RTL validation, compile `model_game_frames.c` and run it with `--vectors` to export the actual packed commands and CPU pixels. From the directory containing its two hex files, run `tb_game_frame.v` with Icarus and the same Quartus simulation library, and pass `+commands=N` where N is half the word-file line count. One tested Halloween scene issued 1,089 commands and completed in 45,824 simulated fabric cycles with modeled DDR latency. All 76,800 pixels matched the reference through the RTL's BRAM read port. That is a simulation result, with no physical bandwidth, IRQ delivery or display latency measurement.
