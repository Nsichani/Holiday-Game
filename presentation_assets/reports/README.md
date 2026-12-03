# Quartus evidence

| Design | ALMs needed | Registers | Block memory bits | M10K | DSP | PLL | Pins | Flow time |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Verified accelerator system | 4,407 / 41,910 | 7,297 | 61,790 / 5,662,720 | 16 / 553 | 0 / 112 | 1 / 6 | 172 / 314 | 40:02 |
| Accelerator hierarchy node | 260.7 | 387 dedicated logic registers | 0 | 0 | 0 | — | — | — |

The fractional ALM result is the Fitter's reported entity metric. Its row also lists 303.3 ALMs used in final placement and 394 combinational ALUTs. This is a hierarchy attribution in the accelerator build. A separate integration glue change and replacement of a debug master mean it cannot be interpreted as a system-level delta.

The reference compile transcript is retained and reports completion in 12:59:14 of tool elapsed time. Its original fitter resource summary was unavailable. Runtime conditions across the two compilations were uncontrolled. An incremental resource count from a comparable baseline cannot be computed from these artifacts.

## Timing and clocks

- The board clock driving the accelerator and bridge fabric is nominally 50 MHz. The PLL produces the nominal 65 MHz HDMI clock and 130 MHz video pipeline clock. These configured values are not oscillator measurements.
- The delivered image passed physical rendering. Its original TimeQuest run did not associate the top-level 50 MHz fabric clock with a timing constraint. Positive setup (+1.573 ns) and hold (+0.076 ns) slacks in that report apply to timed paths only. They cannot establish system timing closure.
- `constraint-reanalysis/` is the original fitted netlist reopened with the top-level SDC explicitly assigned. Worst setup slack was −1.310 ns on the 130 MHz PLL clock, with −43.480 ns TNS for that group. Worst hold slack was −0.356 ns on the 50 MHz fabric clock, with −2.554 ns TNS at the same corner. Worst recovery slack was −8.578 ns on that clock, with −3161.708 ns TNS. These are per clock and corner, without summing duplicate corner models. Slow 100°C same-clock Fmax was 55.44 MHz for the fabric clock and 111.09 MHz for the 130 MHz video clock. Fmax does not account for the observed recovery and hold violations.
- A separate full refit was launched with the SDC assigned. The reanalysis evidence remains separate from the new fit. Neither report replaces physical qualification of a newly generated bitstream.
