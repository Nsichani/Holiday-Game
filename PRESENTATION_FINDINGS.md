# ENEB454 presentation findings

## Optimized FPGA measurements

On the physical DE10-Nano, the optimized FPGA prepared display-ready frames in
**0.920 ms median** versus **2.885 ms** for the CPU, a **3.14× speedup** and
**68.1% lower latency**. The FPGA won frame preparation in all 16 theme and
enemy-count groups. Both backends used the same deterministic scenes and
candidate boot, with 960 timed frames per target and backend.

| Timing interval | CPU median | FPGA median |
|---|---:|---:|
| Logical RGB332 rasterization | 0.176 ms | 0.816 ms |
| Display-ready frame preparation | 2.885 ms | 0.920 ms |
| Consecutive submissions with display backpressure | 2.878 ms | 16.648 ms |

The display-ready result includes command construction, upload, and interrupt
completion. The previous page-flip wait was timed separately at 15.718 ms median.
The consecutive-submission run includes page-flip backpressure. It does not
measure monitor refresh rate or input-to-photon latency.

U-Boot and Linux confirmed accelerator ID `0x47584632`. All 48 FPGA
pixel-check groups matched the CPU reference, with 76,800 pixels checked per
group. Linux recorded 3,168 hardware IRQs, including warm-up and pixel-check
frames. Quartus reported +1.573 ns setup slack, +0.076 ns hold slack, and a
−6.050 ns fabric reset recovery violation. Physical validation passed on this
unit, and static reset recovery remains open.

- [Per-group statistics](presentation_assets/batch_frame_statistics.csv)
- [Logical drawing chart](presentation_assets/figures/batch_logical_latency.svg)
- [Display-ready chart](presentation_assets/figures/batch_ready_latency.svg)
- [Consecutive submissions chart](presentation_assets/figures/batch_display_latency.svg)
- [Optimized architecture diagram](presentation_assets/OPTIMIZED_ARCHITECTURE.md)
- [Raw measurements and validation evidence](experiments/batch/physical/)

## Historical rectangle accelerator and demonstration

The following results cover the original DDR pixel-write accelerator used in the
recorded demonstration.

### Historical benchmark results

The original matched workload issued 256 rectangles and 395,893 pixel writes in each batch. All 32 batches per backend passed framebuffer verification.

| Backend | Mean | Median | Min–max | Sample SD | p95 | p99 |
|---|---:|---:|---:|---:|---:|---:|
| CPU | 1.202 ms | 1.184 ms | 1.182–1.648 ms | 0.082 ms | 1.227 ms | 1.521 ms |
| FPGA | 12.970 ms | 12.948 ms | 12.925–13.252 ms | 0.066 ms | 13.086 ms | 13.206 ms |

CPU was **10.79× faster**. In the new scaling sweep, every recorded batch also matched the reference pixels. Each row below is the mean of 60 measurements per backend after five warm-up runs. The labels give the number of physical rectangle commands in each batch.

| Workload | CPU | FPGA | FPGA/CPU wall time |
|---|---:|---:|---:|
| 10 × 8×8 | 0.0063 ms | 0.0574 ms | 9.08× |
| 10 × 64×64 | 0.126 ms | 1.281 ms | 10.17× |
| 10 × 256×256 | 1.792 ms | 19.916 ms | 11.11× |
| 10 × 1024×768 | 20.541 ms | 238.418 ms | 11.61× |
| 2,000 × 8×8 | 0.607 ms | 11.127 ms | 18.32× |

FPGA effective payload throughput increased from about **45 MB/s** for small rectangles to **132 MB/s** at full screen. The CPU also gained throughput as size increased and reached **1,531 MB/s** in that full-screen batch. These rates are based on submitted pixel bytes divided by wall time. Overwrites count again and physical DDR traffic was not instrumented. No tested size or command count crossed over in favor of this FPGA design. [Rectangle statistics and full sweep](presentation_assets/rectangle_statistics.csv)

### Live gameplay

Each value averages three scripted runs. FPS counts completed game renders. The benchmark did not instrument HDMI presentation timestamps or input-to-photon latency.

| Theme | CPU renders/s | FPGA renders/s | CPU mean render | FPGA mean render | CPU core use, CPU / FPGA mode |
|---|---:|---:|---:|---:|---:|
| Halloween | 34.28 | 13.75 | 4.11 ms | 62.62 ms | 14.44% / 85.96% |
| Christmas | 34.42 | 18.56 | 3.63 ms | 43.74 ms | 12.78% / 81.17% |
| Space | 33.67 | 14.35 | 5.22 ms | 59.57 ms | 17.85% / 85.44% |

A controlled rendering test held the scene at 12 zombies and four bullets across 60 analyzed frames per theme and backend. CPU averaged 3.69–5.30 ms per frame, versus 46.66–66.59 ms on FPGA. The latter corresponds to about 15–21 render-only frames/s. A separate fixed scene repeat matched the final framebuffer digest in all three themes. CPU render-only capacity exceeded the game's normal pacing. [Live and fixed-scene statistics](presentation_assets/gameplay_statistics.csv)

## Why this implementation is slower

- **Fixed host cost dominates the smallest commands.** The instrumented 1×1 workload measured about 5.62 µs end to end per rectangle, of which 2.96 µs fell in the six-store submission window and 1.09 µs in the completion window. The accelerator counted two nominal 50 MHz cycles, about 0.04 µs. Those windows include instrumentation and cannot isolate per-store bridge latency. A separate idle status read loop measured 441 ns per MMIO read versus 2.57 ns per local volatile load, about 171×. Busy polling has different contention and branch behavior.
- **Larger commands spend most of their time moving data.** At 256×256 the hardware counted about 1.988 ms per rectangle out of 1.994 ms instrumented wall time. The 32-bit Avalon master emits one pixel per accepted transaction and stalls when the fabric asserts waitrequest. It does not issue write bursts. Its ideal no-stall payload ceiling at 50 MHz is 200 MB/s. A 128-bit bridge downstream does not widen each accelerator pixel or create a burst in our RTL. Arbitration, interconnect handling, and DDR service are plausible contributors to stalls. The counters cannot isolate them.
- **The CPU is working during FPGA mode.** Polling keeps the host runnable. In the fixed Space scene, 524 box calls and 16 line calls expand to 4,220 hardware commands because a logical line pixel is submitted as a small rectangle. The verified CPU renderer uses a small logical canvas and contiguous scaled row copies. The synthetic CPU renderer writes contiguous row pixels. No CPU cache policy or cache-miss rate was measured.
- **Buffered presentation has a measurable cost.** The FPGA mode's completed-frame copy took about 16.5 ms per frame. CPU scaling and presentation took about 2.85 ms. The user confirmed that buffered presentation removed the visible flashing. The copy is included in the game rendering measurements and excluded from the synthetic physical-rectangle batches.

For a next iteration, a command FIFO with batching addresses the per-rectangle MMIO cost. A wider burst-capable write master targets large fills. Frame-completion interrupts or event-driven waits address CPU occupancy. Direct page flipping between hardware-renderable buffers could remove the copy if both buffers were safely reserved and the video reader could switch at frame boundaries. Each idea needs its own equivalent workload and correctness checks.

## Suggested slides

| Slide | Main point and supporting asset |
|---|---|
| 1. Objective and proof | Display the live board. Explain that an FPGA-generated test rectangle was read back from DDR before launching the game. |
| 2. Architecture | Use the [hardware block diagram](presentation_assets/figures/architecture.svg) and point out the separate command and video paths. |
| 3. Hardware/software contract | Show the register table and the [state diagram](presentation_assets/figures/accelerator_state.svg). Explain why counters advance differently during a stall. |
| 4. Debugging and reliability | UART distinguished FPGA programming from HDMI initialization. A RAM-only Linux boot and explicit video reader startup restored display. Buffered presentation removed flashing. |
| 5. Matched experiment | Show [mean wall time](presentation_assets/figures/matched_wall_time.svg), then [size scaling](presentation_assets/figures/rectangle_size.svg) and [command scaling](presentation_assets/figures/command_count.svg). |
| 6. Gameplay | Show [render rates](presentation_assets/figures/gameplay_fps.svg) and [controlled latency](presentation_assets/figures/frame_latency.svg). Distinguish gameplay pacing from render-only capacity. |
| 7. Resources and limitations | Show [utilization](presentation_assets/figures/hardware_utilization.svg) and [timing windows](presentation_assets/figures/timing_overhead.svg). Close with batching, bursts, and page flipping as separate next experiments. |

## Possible professor questions

**How do you know the FPGA drew the pixels?** U-Boot read back eight exact DDR words after starting the FPGA, and Linux verified the 4×4 region and adjacent border. Each synthetic benchmark then compared the full framebuffer with a software replay.

**Why are FPS and reciprocal rendering latency different?** The live loop includes gameplay work and waits, and the instrumented FPS counts application frame renders. The reciprocal render latency is capacity under a specific workload. HDMI refresh is a separate quantity.

**Does a wider bridge guarantee higher bandwidth?** The current accelerator issues narrow single-pixel writes. Wider transfers would require explicit burst and pixel aggregation logic, with measurement to confirm the benefit.

**What did the accelerator cost in FPGA resources?** The whole design used 4,407 ALMs and 7,297 registers. The fitter attributes 260.7 ALMs needed and 387 dedicated logic registers to the accelerator hierarchy. The reference resource summary is unavailable, so the integration's net resource delta cannot be established.

**Did the physical demo pass FPGA timing signoff?** The tested image worked on this physical board. The original report omitted the fabric clock constraint, and constrained analysis of that netlist exposed timing violations. Separate refit results and their scope are recorded with the Quartus evidence.

[Methodology](presentation_assets/METHODOLOGY.md) · [Architecture and register map](presentation_assets/ARCHITECTURE.md) · [Code excerpts](presentation_assets/CODE_EXCERPTS.md) · [Quartus evidence](presentation_assets/reports/README.md) · [Deployment and checkpoint](presentation_assets/DEPLOYMENT.md)
