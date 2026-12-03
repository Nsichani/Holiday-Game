# Optimized candidate build evidence

Quartus Prime Lite 22.1std.0 completed the build of RTL checkpoint 9acfe75 in
1 hour 3 minutes 8 seconds, with 0 errors and 635 warnings. The compressed
candidate image was generated locally, and its checksum was verified.

| Whole design metric | Verified polling build | Optimized candidate |
| --- | ---: | ---: |
| ALMs | 4,407 | 3,910 |
| Registers | 7,297 | 6,047 |
| Logical block memory bits | 61,790 | 1,290,590 |
| Physical RAM blocks | 16 | 176 |
| DSP blocks | 0 | 0 |
| PLLs | 1 | 1 |

The numbers describe complete system builds. The candidate replaced portions
of the old accelerator and presentation logic. The synthesis RAM summary
attributes 1,228,800 logical memory bits to the new framebuffer.

The 50 MHz fabric clock is constrained. Across reported corners, the minimum
setup slack is +1.573 ns and minimum hold slack is +0.076 ns, both with zero
TNS. Recovery timing fails on FPGA_CLK1_50 at −6.050 ns, with −2403.872 ns
TNS. The earlier legacy timing refit also flagged recovery on that clock.
These reports support a controlled bench test with recovery available. Full
timing closure, physical IRQ delivery, physical pixel matches, and a speedup
are pending.
