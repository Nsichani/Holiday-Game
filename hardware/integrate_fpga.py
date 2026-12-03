#!/usr/bin/env python3
from pathlib import Path
import re, shutil, hashlib
root=Path.cwd()
p=root/'soc_system/synthesis/soc_system.v'
r=root/'ip/gfx_rect_accel/gfx_rect_accel.v'
q=root/'DE10_NANO_SOC_FB.qsf'
for f in (p,r,q):
    if not f.is_file(): raise SystemExit(f'Missing {f}; run from FPGA project directory')
s=p.read_text(); rtl=r.read_text(); qsf=q.read_text()
if 'ENEB454_ACCEL_PATCH' in s: raise SystemExit('Patch already applied; no changes made')
# Reuse the existing HPS-only JTAG master's Avalon port; the video reader retains its own port.
pattern=r'\tsoc_system_f2sdram_only_master\s*#\(.*?\)\s*hps_only_master\s*\(.*?\);'
# Restrict match to one instance, not preceding JTAG instances.
pattern=r'\tsoc_system_f2sdram_only_master\s*#\([^)]*\([^)]*\).*?\)\s*hps_only_master\s*\([^;]*\);'
# Find exact instance boundaries with nearest preceding module declaration.
end=s.index(';',s.index(') hps_only_master ('))+1
start=s.rfind('\tsoc_system_f2sdram_only_master #(',0,end)
assert start>=0 and 'master_address' in s[start:end] and ') f2sdram_only_master (' not in s[start:end]
s=s[:start]+'''\t// ENEB454_ACCEL_PATCH: repurpose HPS-only debug master, keeping video arbitration.
    assign hps_only_master_master_read = 1'b0;
    wire gfx_select = (mm_bridge_0_m0_address[17:6] == (18'h32000 >> 6));
    wire gfx_read = gfx_select && mm_bridge_0_m0_read && !gfx_wait;
    wire gfx_write = gfx_select && mm_bridge_0_m0_write && !gfx_wait && (&mm_bridge_0_m0_byteenable);
    wire [31:0] gfx_read_data, legacy_read_data;
    wire legacy_wait, legacy_valid;
    reg gfx_valid;
    reg [31:0] gfx_response;
    reg [7:0] legacy_pending;
    wire legacy_read = !gfx_select && !gfx_valid && mm_bridge_0_m0_read;
    wire legacy_write = !gfx_select && !gfx_valid && mm_bridge_0_m0_write;
    wire gfx_wait = (legacy_pending != 0) || gfx_valid;
    assign mm_bridge_0_m0_waitrequest = gfx_select ? gfx_wait : (gfx_valid || legacy_wait);
    assign mm_bridge_0_m0_readdata = gfx_valid ? gfx_response : legacy_read_data;
    assign mm_bridge_0_m0_readdatavalid = gfx_valid || legacy_valid;
    always @(posedge clk_clk) begin
        if (rst_controller_reset_out_reset) begin
            gfx_valid <= 0;
            gfx_response <= 0;
            legacy_pending <= 0;
        end else begin
            gfx_valid <= gfx_read;
            if (gfx_read) gfx_response <= gfx_read_data;
            case ({legacy_read && !legacy_wait, legacy_valid})
                2'b10: legacy_pending <= legacy_pending + 1'b1;
                2'b01: legacy_pending <= legacy_pending - 1'b1;
                default: legacy_pending <= legacy_pending;
            endcase
        end
    end
    gfx_rect_accel gfx_rect_0 (
        .clk(clk_clk), .reset_n(~rst_controller_reset_out_reset),
        .avs_address(mm_bridge_0_m0_address[5:2]),
        .avs_read(gfx_read), .avs_readdata(gfx_read_data),
        .avs_write(gfx_write), .avs_writedata(mm_bridge_0_m0_writedata),
        .avm_address(hps_only_master_master_address),
        .avm_write(hps_only_master_master_write),
        .avm_writedata(hps_only_master_master_writedata),
        .avm_byteenable(hps_only_master_master_byteenable),
        .avm_waitrequest(hps_only_master_master_waitrequest)
    );
'''+s[end:]
# Change only interconnect 2 port bindings, leaving bridge itself unchanged.
a=s.index('soc_system_mm_interconnect_2 mm_interconnect_2 ('); b=s.index(';',a)+1
part=s[a:b]
for port,new in {'waitrequest':'legacy_wait','readdata':'legacy_read_data','readdatavalid':'legacy_valid','read':'legacy_read','write':'legacy_write'}.items():
    pat=r'(\.mm_bridge_0_m0_'+port+r'\s*\()mm_bridge_0_m0_'+port+r'(\))'
    part,n=re.subn(pat,lambda m:m[1]+new+m[2],part); assert n==1,port
s=s[:a]+part+s[b:]
# Restrict DMA to visible framebuffer only, even if software passes an invalid base.
old='if(rw!=0 && rh!=0 && rw<=MAX_W && rh<=MAX_H &&'
assert old in rtl and 'MAX_W=1024, MAX_H=768, PITCH=4096' in rtl
rtl=rtl.replace(old,"if(framebuffer_base==32'h3f000000 && rw!=0 && rh!=0 && rw<=MAX_W && rh<=MAX_H &&")
for f in (p,r,q):
    backup=f.with_name(f.name+'.pre_accel')
    if not backup.exists(): shutil.copy2(f,backup)
p.write_text(s); r.write_text(rtl)
line='set_global_assignment -name VERILOG_FILE ip/gfx_rect_accel/gfx_rect_accel.v'
if line not in qsf: q.write_text(qsf+'\n'+line+'\n')
print('Patched generated HDL. Control offset 0x32000 (physical 0xff232000).')
print('DMA restricted to 0x3f000000, 1024x768, 32-bit pixels.')
print('Original files saved as .pre_accel. Build before deployment.')
