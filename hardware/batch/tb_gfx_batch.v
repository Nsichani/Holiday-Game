`timescale 1ns/1ps
module tb_gfx_batch;
    reg clk=0, vid_clk=0, reset=1;
    always #10 clk=!clk;
    always #7 vid_clk=!vid_clk;
    reg [3:0] reg_addr=0;
    reg [31:0] reg_data=0;
    reg reg_write=0;
    wire [31:0] reg_out, dma_addr;
    wire dma_read, irq, active, de, hs, vs;
    wire [23:0] rgb;
    reg dma_wait=0, dma_valid=0;
    reg [31:0] dma_data=0;
    reg [31:0] commands [0:7];
    integer elapsed=0, requested=0, delay=0;
    reg [2:0] index;

    gfx_batch dut(clk,reset,reg_addr,reg_write,reg_data,reg_out,irq,dma_addr,
                  dma_read,dma_wait,dma_valid,dma_data,vid_clk,active,de,hs,vs,rgb);

    always @(posedge clk) begin
        elapsed <= elapsed+1;
        dma_wait <= (elapsed % 3 == 0);
        dma_valid <= 0;
        if (dma_read && !dma_wait) begin
            if (delay != 0 || dma_addr < 32'h3f800000 || dma_addr > 32'h3f80001c ||
                dma_addr[1:0] != 0) $fatal(1,"invalid DMA request %h",dma_addr);
            index <= dma_addr[4:2];
            delay <= 2;
            requested <= requested+1;
        end else if (delay != 0) begin
            delay <= delay-1;
            if (delay == 1) begin dma_valid<=1; dma_data<=commands[index]; end
        end
        if (elapsed > 10000) $fatal(1,"timeout");
    end

    task write_reg(input [3:0] address, input [31:0] value);
        begin
            @(negedge clk); reg_addr=address; reg_data=value; reg_write=1;
            @(negedge clk); reg_write=0;
        end
    endtask

    task expect_reg(input [3:0] address, input [31:0] value);
        begin
            @(negedge clk); reg_addr=address;
            #1;
            if (reg_out !== value)
                $fatal(1,"reg %0d got %h expected %h",address,reg_out,value);
        end
    endtask

    task command(input integer at, input [8:0] x0, x1,
                 input [7:0] y0, y1, color);
        begin
            {commands[at+1], commands[at]} = {22'd0,color,y1,x1,y0,x0};
        end
    endtask

    task pixel(input integer x, y, input [7:0] color);
        begin
            write_reg(5, y*320+x);
            repeat (2) @(negedge clk);
            expect_reg(5, {24'd0,color});
        end
    endtask

    initial begin
        command(0,0,319,0,239,8'h01);
        command(2,14,18,1,2,8'hfe);
        command(4,16,16,2,2,8'h87);
        command(6,319,319,239,239,8'hff);
        repeat (6) @(negedge clk);
        reset=0;
        expect_reg(0,32'h47584632);
        write_reg(2,4); write_reg(1,3);
        wait (irq);
        expect_reg(4,76811+1);
        if (requested != 8) $fatal(1,"DMA count %0d",requested);
        pixel(13,1,8'h01);
        pixel(14,1,8'hfe); pixel(18,2,8'hfe); pixel(19,1,8'h01);
        pixel(16,2,8'h87); pixel(319,239,8'hff);
        write_reg(1,4);
        if (irq) $fatal(1,"IRQ failed to clear");
        // A queued frame must wait for the previous page flip.
        command(0,0,0,0,0,8'hff);
        write_reg(2,1); write_reg(1,1);
        repeat (9) @(negedge clk);
        if (requested != 8 || irq) $fatal(1,"render started before prior page flipped");
        // Skip blank scan intervals in this focused simulation.
        @(negedge vid_clk); dut.h=1342; dut.v=805;
        wait (active);
        // The next 1024x768 frame is sourced from the completed bank.
        @(negedge vid_clk); dut.h=30; dut.v=24;
        wait (dut.h == 32 && dut.v == 24);
        @(negedge vid_clk);
        @(negedge vid_clk);
        if (!de || rgb !== 24'h000055) $fatal(1,"scanout mismatch %h",rgb);
        repeat (2) begin
            @(negedge vid_clk);
            if (!de || rgb !== 24'h000055) $fatal(1,"horizontal pixel repeat failed");
        end
        wait (irq);
        expect_reg(4,1);
        pixel(0,0,8'hff);
        write_reg(1,4);
        command(0,319,320,0,0,8'haa);
        write_reg(2,1); write_reg(1,1);
        wait (irq);
        expect_reg(1,12);
        expect_reg(4,0);
        write_reg(1,4);
        write_reg(2,8193); write_reg(1,1);
        wait (irq);
        expect_reg(1,12);
        if (requested != 12) $fatal(1,"oversized batch accessed DDR");
        $display("PASS: DMA stalls, ordered 16-lane writes, bounds, page flip, scanout and IRQ/ACK");
        $finish;
    end
endmodule
