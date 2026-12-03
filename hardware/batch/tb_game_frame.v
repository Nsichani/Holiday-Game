`timescale 1ns/1ps
// Feed a packed production scene from model_game_frames --vectors.
module tb_game_frame;
    reg clk=0, video_clk=0, reset=1;
    always #10 clk=!clk;
    always #7 video_clk=!video_clk;
    reg [3:0] reg_addr=0;
    reg [31:0] reg_data=0;
    reg reg_write=0;
    wire [31:0] reg_out, dma_addr;
    wire dma_read, irq;
    reg dma_valid=0;
    reg [31:0] dma_data=0;
    reg [31:0] commands [0:16383];
    reg [7:0] expected [0:76799];
    integer command_count, cycle=0, read_timer=0, requested=0;
    reg [13:0] address;
    wire stall = (cycle % 7 == 0);
    integer i;

    gfx_batch dut(clk,reset,reg_addr,reg_write,reg_data,reg_out,irq,dma_addr,
                  dma_read,stall,dma_valid,dma_data,video_clk,,,,,);

    always @(posedge clk) begin
        cycle <= cycle+1;
        dma_valid <= 0;
        if (dma_read && !stall) begin
            if (read_timer != 0 || dma_addr != 32'h3f800000+requested*4 ||
                requested >= command_count*2)
                $fatal(1,"out-of-order or out-of-range DDR read");
            address <= dma_addr[15:2];
            requested <= requested+1;
            read_timer <= 12;
        end else if (read_timer != 0) begin
            read_timer <= read_timer-1;
            if (read_timer == 1) begin
                dma_valid <= 1;
                dma_data <= commands[address];
            end
        end
        if (cycle > 200000) $fatal(1,"scene simulation timeout");
    end

    task write_reg(input [3:0] address, input [31:0] value);
        begin
            @(negedge clk); reg_addr=address; reg_data=value; reg_write=1;
            @(negedge clk); reg_write=0;
        end
    endtask

    initial begin
        if (!$value$plusargs("commands=%d",command_count) ||
            command_count < 1 || command_count > 8192) $fatal(1,"invalid command count");
        $readmemh("game-command-words.hex",commands,0,2*command_count-1);
        $readmemh("game-reference-pixels.hex",expected);
        repeat (6) @(negedge clk);
        reset=0;
        write_reg(2,command_count); write_reg(1,1);
        wait (irq);
        if (requested != command_count*2) $fatal(1,"incomplete DDR read sequence");
        @(negedge clk); reg_addr=3;
        #1 $display("Modeled DDR latency, %0d commands, %0d fabric cycles",command_count,reg_out);
        write_reg(1,4);
        if (irq) $fatal(1,"IRQ did not clear");
        // Check every pixel in the actual on-chip banks through the scanout read port.
        for (i=0;i<76800;i=i+1) begin
            @(negedge video_clk);
            dut.front=1;
            dut.logical_x=i%320;
            dut.logical_y=i/320;
            @(negedge video_clk);
            if (dut.scan_data[(i%16)*8 +: 8] !== expected[i])
                $fatal(1,"RTL pixel mismatch at linear index %0d",i);
        end
        $display("PASS: all 76,800 game pixels match CPU reference");
        $finish;
    end
endmodule
