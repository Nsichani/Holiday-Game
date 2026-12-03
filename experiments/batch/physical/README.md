# Physical DE10-Nano validation

The compressed M10K candidate with CRC32 `dd033342` booted temporarily. U-Boot
and Linux both read accelerator ID `0x47584632`. The stock and legacy demo
images retained their verified hashes. The Linux overlay and interrupt driver
registered GIC SPI 43 (hardware IRQ 75, Linux IRQ 227 in this boot).

Each of the six CSVs contains 960 timed frames, with 60 samples in each of 16
theme and enemy-count groups. The CPU and FPGA ran sequentially on the same
candidate boot with the same scene fixtures and framebuffer geometry. Before
each FPGA group, the harness read 76,800 RGB332 pixels from the drawing RAM
and compared them with the CPU reference. All 48 groups passed. Timed samples
recorded one completion IRQ per FPGA frame. The board interrupt counter
increased from 0 to 3,168, accounting for 2,880 timed frames, 240 warm-up frames
and 48 pixel-validation frames.

| Target | CPU median | FPGA median | CPU time ÷ FPGA time |
|---|---:|---:|---:|
| Logical rasterization | 0.176 ms | 0.816 ms | 0.22× |
| Display-ready frame preparation | 2.885 ms | 0.920 ms | 3.14× |
| Consecutive frames with display backpressure | 2.878 ms | 16.648 ms | 0.17× |

The table pools 960 timed samples per backend per target. Display-ready FPGA
time includes command construction, upload and interrupt completion. Measured
median upload was 0.039 ms and median completion wait was 0.815 ms. The previous
page-flip wait had a separate 15.718 ms median. The FPGA won display-ready
preparation in all 16 groups, with group median speedups from 1.42× to 5.06×.
The consecutive-submission result includes backpressure and does not measure
display refresh or input-to-photon latency.

The candidate has +1.573 ns worst setup slack and +0.076 ns worst hold slack.
Worst reset recovery slack is −6.050 ns on FPGA_CLK1_50. The board run verifies
function and timing measurements on this unit. The recovery path still fails
static timing signoff.

[Per-group statistics](../../../presentation_assets/batch_frame_statistics.csv)
include percentiles, CPU time, fabric counters, upload and IRQ wait.
[Board verification](board-verification.txt) records the loaded ID and hashes.
