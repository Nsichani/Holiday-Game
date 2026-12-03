`timescale 1ns/1ps
module rect_tb;
    reg clk = 0, reset_n = 0, write = 0, stall = 0;
    reg [3:0] reg_addr;
    reg [31:0] data;
    wire submit;
    wire [31:0] addr, pixel, response;
    wire [3:0] enable;
    integer accepted = 0;
    integer ticks = 0;

    always #10 clk = !clk;
    always @(posedge clk) begin
        if (submit) begin
            if (addr !== 32'h3f2feff8 + (accepted / 2) * 4096 +
                        (accepted % 2) * 4 ||
                pixel !== 32'h12345678 || enable !== 4'b1111)
                $fatal(1, "incorrect address, color or byte enables");
            ticks = ticks + 1;
            if (!stall) accepted = accepted + 1;
        end
    end

    gfx_rect_accel dut(clk, reset_n, reg_addr, 1'b1, response, write, data,
                       addr, submit, pixel, enable, stall);

    task put(input [3:0] slot, input [31:0] value);
        begin
            @(negedge clk);
            reg_addr = slot;
            data = value;
            write = 1;
            @(negedge clk);
            write = 0;
        end
    endtask

    task check(input [3:0] slot, input [31:0] value);
        begin
            reg_addr = slot;
            #1;
            if (response !== value) $fatal(1, "register %d: got %h", slot, response);
        end
    endtask

    initial begin
        repeat (2) @(negedge clk);
        reset_n = 1;
        check(0, 32'h47584631);
        check(8, 4096);
        put(2, 32'h3f000000);
        put(3, 1022);
        put(4, 766);
        put(5, 2);
        put(6, 2);
        put(7, 32'h12345678);
        stall = 1;
        put(1, 1);
        check(1, 2);
        repeat (5) @(negedge clk);
        check(10, 0);
        @(negedge clk);
        stall = 0;
        repeat (5) @(negedge clk);
        check(1, 4);
        check(9, ticks);
        check(10, 4);
        if (accepted != 4 || submit) $fatal(1, "rectangle completion");
        put(5, 3);
        put(1, 1);
        check(1, 4);
        check(10, 0);
        put(5, 2);
        put(2, 32'h3efff000);
        put(1, 1);
        check(1, 4);
        check(10, 0);
        if (accepted != 4 || submit) $fatal(1, "unexpected write");
        $display("PASS: rectangle, stalls, counters and DMA bounds");
        $finish;
    end
endmodule
