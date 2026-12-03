# CPU preflight on the DE10-Nano

These are physical CPU measurements from the instrumented candidate harness on the
stock boot. Linux reported a 1024×768 32-bit framebuffer and 4096-byte stride.
Board GCC compiled the harness with `-O2 -std=gnu99`. Each target contains
four themes, four enemy counts, five warm-up frames per group, and 60 recorded
samples per group (960 rows per target). CLOCK_MONOTONIC supplies wall time.

`logical` measures the 320×240 RGB332 draw. `ready` also performs scale-three
pixel expansion and writes the CPU framebuffer. Rate capacity is the reciprocal
of median frame time. It differs from paced gameplay FPS and HDMI refresh.
CPU utilization estimates can slightly exceed 100% for short CPU-only calls
because the process-CPU interval includes the surrounding wall-clock calls.

These runs check the benchmark pipeline. The matched speedup calculation requires
rerunning the CPU on the candidate boot and collecting pixel-verified FPGA rows
with interrupt counts. Keep the preflight data separate from that comparison.
