#!/usr/bin/env python3
"""Render the three presentation diagrams as editable SVG and 300 dpi PNG."""
from pathlib import Path
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import FancyBboxPatch

OUT = Path(__file__).resolve().parents[1] / "figures"
OUT.mkdir(exist_ok=True)
BLUE, ORANGE, GREEN = "#267593", "#d45c36", "#34796b"
INK = "#152937"
plt.rcParams.update({"font.family": "DejaVu Sans", "svg.fonttype": "none"})


def canvas(title, subtitle):
    fig, ax = plt.subplots(figsize=(12, 6.7))
    ax.set(xlim=(0, 12), ylim=(0, 6.7))
    ax.axis("off")
    ax.text(.25, 6.35, title, fontsize=21, color=INK, weight="bold")
    ax.text(.25, 5.91, subtitle, fontsize=10.5, color=INK)
    return fig, ax


def box(ax, x, y, w, h, text, color):
    ax.add_patch(FancyBboxPatch((x, y), w, h, boxstyle="round,pad=.06,rounding_size=.12",
                                linewidth=1.5, edgecolor=color, facecolor="white"))
    ax.text(x+w/2, y+h/2, text, ha="center", va="center", fontsize=11,
            color=INK, linespacing=1.35)


def arrow(ax, source, target, caption=None, label=None):
    ax.annotate("", xy=target, xytext=source,
                arrowprops=dict(arrowstyle="-|>", lw=1.7, color="#526774"))
    if caption:
        ax.text(*label, caption, ha="center", va="center", fontsize=8.8,
                color=INK, bbox=dict(pad=.9, color="white", alpha=.95, linewidth=0))


def save(fig, name):
    for suffix in ("svg", "png"):
        path = OUT / f"{name}.{suffix}"
        fig.savefig(path, dpi=300, bbox_inches="tight", pad_inches=.16,
                    metadata={"Date": None} if suffix == "svg" else None)
        if suffix == "svg":
            path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")
    plt.close(fig)


fig, ax = canvas("DE10-Nano hardware architecture",
                 "The ARM issues commands. The FPGA generates pixel writes and independently scans DDR to HDMI.")
box(ax,.3,3.95,2.3,1.15,"ARM Cortex-A9\nLinux game + /dev/mem",BLUE)
box(ax,3.37,3.95,2.37,1.15,"Lightweight HPS→FPGA\nAXI-to-Avalon bridge",BLUE)
box(ax,6.55,3.95,2.1,1.15,"Rectangle engine\n32-bit pixel master",ORANGE)
box(ax,9.45,3.95,2.15,1.15,"FPGA→HPS AXI\nDDR3 controller",ORANGE)
box(ax,9.45,1.55,2.15,1.35,"HPS DDR3 frames\n0x3f000000 draw\n0x3f300000 present",GREEN)
box(ax,6.55,1.55,2.1,1.35,"Legacy video reader\n128-bit burst reads",ORANGE)
box(ax,3.37,1.55,2.37,1.35,"Video timing + PLL\n65 MHz pixel clock",ORANGE)
box(ax,.3,1.55,2.3,1.35,"ADV7513 transmitter\nHDMI monitor",GREEN)
arrow(ax,(2.6,4.52),(3.37,4.52),"MMIO",(2.98,4.82))
arrow(ax,(5.74,4.52),(6.55,4.52))
arrow(ax,(8.65,4.52),(9.45,4.52))
arrow(ax,(10.52,3.95),(10.52,2.90),"pixel writes",(10.57,3.43))
arrow(ax,(9.45,2.22),(8.65,2.22))
arrow(ax,(6.55,2.22),(5.74,2.22))
arrow(ax,(3.37,2.22),(2.6,2.22))
ax.text(.3,.82,"Fabric command and memory interface use the nominal 50 MHz board clock.",color=INK,fontsize=10)
save(fig,"architecture")

fig,ax=canvas("The same game feeds two rendering backends",
              "Input, simulation, clipping, color conversion, artwork and draw ordering are shared.")
box(ax,.4,3.15,2.25,1.4,"Keyboard and ARM\ngame loop\nrectangles + lines",BLUE)
box(ax,3.24,4.10,2.38,1.13,"CPU rasterizer\n320×240 logical canvas",BLUE)
box(ax,6.28,4.10,2.43,1.13,"Scale ×3 and copy\nto framebuffer",BLUE)
box(ax,3.24,2.08,2.38,1.13,"FPGA rasterizer\nphysical pixel writes",ORANGE)
box(ax,6.28,2.08,2.43,1.13,"CPU presents a\ncompleted 3 MiB frame",ORANGE)
box(ax,9.48,3.15,2.1,1.4,"Video frame reader\n→ HDMI display",GREEN)
arrow(ax,(2.65,4.05),(3.24,4.65)); arrow(ax,(2.65,3.55),(3.24,2.65))
arrow(ax,(5.62,4.67),(6.28,4.67)); arrow(ax,(5.62,2.64),(6.28,2.64))
arrow(ax,(8.71,4.67),(9.48,4.13)); arrow(ax,(8.71,2.64),(9.48,3.54))
save(fig,"render_data_flow")

fig,ax=canvas("Rectangle accelerator state and handshake",
              "The RTL uses busy/done flags and two counters to implement the state and raster traversal.")
box(ax,.4,3.85,2.15,1.15,"Idle / DONE\nCPU programs registers",BLUE)
box(ax,3.22,3.85,2.48,1.15,"Start and validate\nbase, size and bounds",BLUE)
box(ax,6.42,3.85,2.28,1.15,"BUSY\nPresent current pixel",ORANGE)
box(ax,9.34,3.85,2.25,1.15,"Write accepted\nIncrement pixel count",ORANGE)
box(ax,6.42,1.53,2.28,1.15,"Advance x or wrap\nand increment y",ORANGE)
box(ax,3.22,1.53,2.48,1.15,"Last pixel\nClear busy, set done",GREEN)
arrow(ax,(2.55,4.42),(3.22,4.42))
arrow(ax,(5.70,4.42),(6.42,4.42),"valid",(6.06,4.69))
arrow(ax,(8.70,4.42),(9.34,4.42))
arrow(ax,(10.45,3.85),(8.70,2.26))
arrow(ax,(6.42,2.10),(5.70,2.10))
arrow(ax,(7.55,2.68),(7.55,3.85),"more pixels",(7.55,3.22))
arrow(ax,(3.22,2.10),(1.47,3.85))
ax.text(.4,.87,"While waitrequest is high, hold address and data and count busy cycles. Invalid parameters complete with zero writes.",
        fontsize=10,color=INK)
save(fig,"accelerator_state")
