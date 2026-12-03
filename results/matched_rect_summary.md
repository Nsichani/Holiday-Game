# DE10-Nano matched rectangle benchmark

Both backends rendered 256 rectangles and issued 395,893 pixel writes per sample to the same physical framebuffer region. All 32 samples per backend passed full region readback. The running accelerator also passed a separate 4×4 DMA check with the surrounding border intact. The FPGA timer includes MMIO submission, completion polling and counter reads. Pixel verification ran after the timing interval. Timing measures the rendering call, with no display refresh or gameplay factor.

| Backend | Mean wall time | Median wall time | Range | Verified |
|---|---:|---:|---:|---:|
| CPU | 1.202 ms | 1.184 ms | 1.182–1.648 ms | 32/32 |
| FPGA | 12.970 ms | 12.948 ms | 12.925–13.252 ms | 32/32 |

The HPS CPU finished this workload 10.79× faster. The accelerator averaged 600,642 cycles per sample, or 12.013 ms at the nominal 50 MHz fabric clock. This reports the current single-command, synchronous DMA design. The gameplay CPU baseline in `cpu_render.csv` times a different workload with logical-canvas rendering and scaling.
