# Optimized render paths

The game builds the same deterministic scene for each renderer. Both paths use
a 320×240 RGB332 logical canvas. The CPU expands pixels before presenting the
frame in DDR. The FPGA expands pixels during HDMI scanout.

```mermaid
flowchart LR
    Scene["ARM game scene"] --> CPU["CPU RGB332 rasterizer"]
    Scene --> Pack["ARM rectangle command packer"]
    CPU --> Expand["CPU scales ×3 and writes framebuffer"]
    Expand --> Read["Legacy DDR video reader"]
    Pack --> DDR["Reserved DDR command list"]
    DDR --> Raster["FPGA 16-pixel span rasterizer"]
    Pack -->|MMIO start| Raster
    Raster --> BRAM["Double-buffered RGB332 M10K RAM"]
    Raster -->|Completion IRQ| Driver["Linux gfx-batch driver"]
    Driver -->|Wake poll| Pack
    BRAM -->|Flip at vertical blank| Scale["FPGA ×3 scanout scaler"]
    Read --> HDMI["HDMI transmitter"]
    Scale --> HDMI
```

The logical benchmark ends when rasterization completes. The display-ready
benchmark includes command preparation, DDR upload, and IRQ completion on the
FPGA path. Wait time for the previous page flip is recorded separately. The
display benchmark also captures backpressure from consecutive frames. These
measurements do not timestamp photons or independently measure monitor refresh.
