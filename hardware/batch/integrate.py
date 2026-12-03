#!/usr/bin/env python3
"""Integrate the batch core into a disposable copy of the verified FPGA project."""
from pathlib import Path
import re
import shutil
import sys

project = Path(sys.argv[1]).resolve()
soc = project / "soc_system/synthesis/soc_system.v"
top = project / "DE10_NANO_SOC_FB.v"
settings = project / "DE10_NANO_SOC_FB.qsf"
batch = Path(__file__).resolve().parent


def once(source, old, new):
    if source.count(old) != 1:
        raise SystemExit(f"Expected one integration anchor {old}")
    return source.replace(old, new)


s = soc.read_text()
if "ENEB454_BATCH_PATCH" in s:
    raise SystemExit("Batch patch already present")
s = once(s, "input  wire        clk_clk,", """input wire batch_video_clk,
        output wire batch_video_active, batch_video_de, batch_video_hs, batch_video_vs,
        output wire [23:0] batch_video_rgb,
        input  wire        clk_clk,""")
s = once(s, "assign hps_only_master_master_read = 1'b0;", """// ENEB454_BATCH_PATCH
    wire batch_irq;
    wire [31:0] legacy_irq0;
    assign hps_0_f2h_irq0_irq = legacy_irq0 | {28'd0,batch_irq,3'd0};
    assign hps_only_master_master_write = 1'b0;
    assign hps_only_master_master_writedata = 32'd0;
    assign hps_only_master_master_byteenable = 4'hf;""")
s = once(s, ".sender_irq    (hps_0_f2h_irq0_irq)", ".sender_irq    (legacy_irq0)")
a = s.index("    gfx_rect_accel gfx_rect_0 (")
b = s.index("    );", a) + len("    );")
s = s[:a] + """    gfx_batch batch (
        .clk(clk_clk), .reset(rst_controller_reset_out_reset),
        .reg_addr(mm_bridge_0_m0_address[5:2]), .reg_write(gfx_write),
        .reg_data(mm_bridge_0_m0_writedata), .reg_out(gfx_read_data),
        .irq(batch_irq), .dma_addr(hps_only_master_master_address),
        .dma_read(hps_only_master_master_read),
        .dma_wait(hps_only_master_master_waitrequest),
        .dma_valid(hps_only_master_master_readdatavalid),
        .dma_data(hps_only_master_master_readdata),
        .video_clk(batch_video_clk), .video_active(batch_video_active),
        .video_de(batch_video_de), .video_hs(batch_video_hs),
        .video_vs(batch_video_vs), .video_rgb(batch_video_rgb)
    );""" + s[b:]
t = top.read_text()
t = once(t, "soc_system u0 (", """wire batch_video_active, batch_video_de, batch_video_hs, batch_video_vs;
wire legacy_de, legacy_hs, legacy_vs;
wire [23:0] batch_video_rgb, legacy_rgb;
assign HDMI_TX_D  = batch_video_active ? batch_video_rgb : legacy_rgb;
assign HDMI_TX_DE = batch_video_active ? batch_video_de : legacy_de;
assign HDMI_TX_HS = batch_video_active ? batch_video_hs : legacy_hs;
assign HDMI_TX_VS = batch_video_active ? batch_video_vs : legacy_vs;

soc_system u0 (
      .batch_video_clk (clk_65),
      .batch_video_active (batch_video_active),
      .batch_video_de (batch_video_de),
      .batch_video_hs (batch_video_hs),
      .batch_video_vs (batch_video_vs),
      .batch_video_rgb (batch_video_rgb),""")
for port, wire in (("vid_data", "legacy_rgb"), ("vid_datavalid", "legacy_de"),
                   ("vid_v_sync", "legacy_vs"), ("vid_h_sync", "legacy_hs")):
    t, count = re.subn(r"(\balt_vip_itc_0_clocked_video_" + port + r"\s*\()\s*HDMI_[A-Z_]+\s*(\))",
                       lambda match: match[1] + wire + match[2], t)
    if count != 1:
        raise SystemExit(f"Expected one legacy video port {port}")
q = once(settings.read_text(), "VERILOG_FILE ip/gfx_rect_accel/gfx_rect_accel.v",
         "VERILOG_FILE gfx_batch.v").rstrip() + "\nset_global_assignment -name SDC_FILE batch.sdc\n"
shutil.copyfile(batch / "gfx_batch.v", project / "gfx_batch.v")
shutil.copyfile(batch / "batch.sdc", project / "batch.sdc")
soc.write_text(s)
top.write_text(t)
settings.write_text(q)
