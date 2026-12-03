// ENEB454 32-bit rectangle accelerator.
// EXPERIMENTAL: must be connected to an existing Avalon pixel RAM in Quartus.
// Slave is word-addressed; master is byte-addressed, 32-bit with byteenable.
module gfx_rect_accel (
 input wire clk, input wire reset_n,
 input wire [3:0] avs_address, input wire avs_read,
 output reg [31:0] avs_readdata,
 input wire avs_write, input wire [31:0] avs_writedata,
 output wire [31:0] avm_address, output wire avm_write,
 output wire [31:0] avm_writedata, output wire [3:0] avm_byteenable,
 input wire avm_waitrequest
);
 localparam [31:0] MAGIC=32'h47584631;
 localparam [31:0] MAX_W=1024, MAX_H=768, PITCH=4096;
 reg [31:0] framebuffer_base, rx, ry, rw, rh, color;
 reg [31:0] cur_x, cur_y, cycles, pixels;
 reg busy, done;
 wire [31:0] byte_address =
     framebuffer_base + ((ry + cur_y) << 12) + ((rx + cur_x) << 2);
 assign avm_address = byte_address & 32'hfffffffc;
 assign avm_byteenable = 4'b1111;
 assign avm_writedata = color;
 assign avm_write = busy;
 always @(*) begin
   avs_readdata=0;
   if(avs_read) case(avs_address)
     4'd0: avs_readdata=MAGIC;
     4'd1: avs_readdata={29'b0,done,busy,1'b0};
     4'd2: avs_readdata=framebuffer_base;
     4'd3: avs_readdata=rx;
     4'd4: avs_readdata=ry;
     4'd5: avs_readdata=rw;
     4'd6: avs_readdata=rh;
     4'd7: avs_readdata=color;
     4'd8: avs_readdata=PITCH;
     4'd9: avs_readdata=cycles;
     4'd10:avs_readdata=pixels;
     default:avs_readdata=0;
   endcase
 end
 always @(posedge clk or negedge reset_n) begin
   if(!reset_n) begin
     framebuffer_base<=0;rx<=0;ry<=0;rw<=0;rh<=0;
     color<=0;cur_x<=0;cur_y<=0;cycles<=0;pixels<=0;
     busy<=0;done<=0;
   end else begin
     if(avs_write && !busy) case(avs_address)
       4'd2: framebuffer_base<=avs_writedata;
       4'd3: rx<=avs_writedata;
       4'd4: ry<=avs_writedata;
       4'd5: rw<=avs_writedata;
       4'd6: rh<=avs_writedata;
       4'd7: color<=avs_writedata;
       4'd1: if(avs_writedata[0]) begin
         cycles<=0;pixels<=0;cur_x<=0;cur_y<=0;done<=0;
         if(framebuffer_base==32'h3f000000 && rw!=0 && rh!=0 && rw<=MAX_W && rh<=MAX_H &&
            rx<MAX_W && ry<MAX_H && rx<=MAX_W-rw && ry<=MAX_H-rh)
           busy<=1;
         else done<=1;
       end
       default:begin end
     endcase
     if(busy) begin
       cycles<=cycles+1'b1;
       if(!avm_waitrequest) begin
         pixels<=pixels+1'b1;
         if(cur_x+1'b1<rw) cur_x<=cur_x+1'b1;
         else begin
           cur_x<=0;
           if(cur_y+1'b1<rh) cur_y<=cur_y+1'b1;
           else begin busy<=0;done<=1;end
         end
       end
     end
   end
 end
endmodule
