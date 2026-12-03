// RGB332 rectangles. Software owns the reserved DDR command buffer until START.
module gfx_batch (
    input wire clk, reset,
    input wire [3:0] reg_addr,
    input wire reg_write,
    input wire [31:0] reg_data,
    output reg [31:0] reg_out,
    output wire irq,
    output wire [31:0] dma_addr,
    output wire dma_read,
    input wire dma_wait, dma_valid,
    input wire [31:0] dma_data,
    input wire video_clk,
    output reg video_active, video_de, video_hs, video_vs,
    output wire [23:0] video_rgb
);
    localparam [31:0] COMMAND_BASE = 32'h3f800000;
    localparam [3:0] IDLE=0, ISSUE_LOW=1, READ_LOW=2, ISSUE_HIGH=3,
                      READ_HIGH=4, VALIDATE=5, FILL=6, WAIT_FLIP=7;
    reg [3:0] state;
    reg [13:0] count, remaining;
    reg [15:0] byte_offset;
    reg [31:0] low;
    reg [10:0] high;
    wire [8:0] left = low[8:0], right = low[25:17];
    wire [7:0] top = low[16:9], bottom = {high[1:0],low[31:26]};
    wire [7:0] color = high[9:2];
    reg [4:0] tile;
    reg [7:0] row;
    reg [12:0] row_address;
    reg [31:0] cycles, pixels;
    reg done, invalid, paint_bank, present;
    reg request, active_request;
    reg [16:0] inspect_pixel;

    // Request/acknowledge toggle. Each accepted flip switches to the other bank.
    (* altera_attribute = "-name SYNCHRONIZER_IDENTIFICATION FORCED" *)
    reg request_meta, request_sync;
    (* altera_attribute = "-name SYNCHRONIZER_IDENTIFICATION FORCED" *)
    reg active_meta, active_sync, reset_meta, reset_sync;
    (* altera_attribute = "-name SYNCHRONIZER_IDENTIFICATION FORCED" *)
    reg ack_meta, ack_sync, front_meta, front_sync;
    reg request_ack, front;
    reg [10:0] h;
    reg [9:0] v, logical_x;
    reg [7:0] logical_y;
    reg [1:0] stretch_x, stretch_y;
    wire picture = h >= 32 && h < 992 && v >= 24 && v < 744;
    reg inside_picture;
    reg [3:0] lane_out;
    wire flip_pending = request != ack_sync;
    wire writing = state == FILL;
    wire [12:0] video_index = ({5'b0,logical_y} << 4) +
                              ({5'b0,logical_y} << 2) + {7'b0,logical_x[9:4]};
    wire [13:0] read_address = (front ? 14'd4800 : 14'd0) + {1'b0,video_index};
    wire [13:0] write_address = (paint_bank ? 14'd4800 : 14'd0) +
        (writing ? ({1'b0,row_address} + {9'b0,tile}) : {1'b0,inspect_pixel[16:4]});
    wire [127:0] scan_data, inspect_data;
    wire [7:0] scan_pixel = inside_picture ? scan_data[lane_out*8 +: 8] : 8'b0;
    wire [4:0] span_end = tile == right[8:4] ? {1'b0,right[3:0]} : 5'd15;
    wire [4:0] span_begin = tile == left[8:4] ? {1'b0,left[3:0]} : 5'd0;

    function [7:0] rgb3;
        input [2:0] value;
        begin
            case (value)
                0: rgb3=0; 1: rgb3=36; 2: rgb3=72; 3: rgb3=109;
                4: rgb3=145; 5: rgb3=182; 6: rgb3=218; 7: rgb3=255;
            endcase
        end
    endfunction
    assign video_rgb = {rgb3(scan_pixel[7:5]),rgb3(scan_pixel[4:2]),{4{scan_pixel[1:0]}}};
    assign irq = done;
    assign dma_addr = COMMAND_BASE + {16'b0,byte_offset};
    assign dma_read = state == ISSUE_LOW || state == ISSUE_HIGH;

    genvar lane;
    generate for (lane=0;lane<16;lane=lane+1) begin: lanes
        (* ramstyle = "M10K, no_rw_check" *) reg [7:0] mem [0:9599];
        reg [7:0] inspected, scan;
        always @(posedge clk) begin
            if (writing && lane >= span_begin && lane <= span_end)
                mem[write_address] <= color;
            inspected <= mem[write_address];
        end
        always @(posedge video_clk) scan <= mem[read_address];
        assign scan_data[lane*8 +: 8] = scan;
        assign inspect_data[lane*8 +: 8] = inspected;
    end endgenerate

    always @* begin
        case (reg_addr)
            0: reg_out=32'h47584632;
            1: reg_out={27'b0,flip_pending,invalid,done,(state != IDLE),1'b0};
            2: reg_out={18'b0,count};
            3: reg_out=cycles;
            4: reg_out=pixels;
            5: reg_out={24'b0,inspect_data[inspect_pixel[3:0]*8 +: 8]};
            default: reg_out=0;
        endcase
    end

    always @(posedge clk) begin
        if (reset) begin
            state<=IDLE; count<=0; remaining<=0; byte_offset<=0;
            done<=0; invalid<=0; cycles<=0; pixels<=0;
            paint_bank<=1; request<=0; active_request<=0;
            ack_meta<=0; ack_sync<=0; front_meta<=0; front_sync<=0;
            inspect_pixel<=0; present<=0;
        end else begin
            ack_meta<=request_ack; ack_sync<=ack_meta;
            front_meta<=front; front_sync<=front_meta;
            if (reg_write && reg_addr == 1 && reg_data[2]) done<=0;
            if (state != IDLE) cycles<=cycles+1'b1;
            case (state)
                IDLE: if (reg_write) begin
                    case (reg_addr)
                        1: begin
                            if (reg_data[3]) active_request<=0;
                            if (reg_data[0]) begin
                                invalid<=0; cycles<=0; pixels<=0; done<=0;
                                remaining<=count; byte_offset<=0;
                                paint_bank<=!front_sync;
                                present<=reg_data[1];
                                if (reg_data[1] && count != 0) active_request<=1;
                                if (count != 0) state<=flip_pending ? WAIT_FLIP : ISSUE_LOW;
                                else begin invalid<=1; done<=1; end
                            end
                        end
                        2: count <= reg_data > 8192 ? 14'd0 : reg_data[13:0];
                        5: if (reg_data < 76800) inspect_pixel<=reg_data[16:0];
                        default: ;
                    endcase
                end
                WAIT_FLIP: if (!flip_pending) begin
                    paint_bank<=!front_sync; state<=ISSUE_LOW;
                end
                ISSUE_LOW: if (!dma_wait) begin
                    if (dma_valid) begin
                        low<=dma_data; byte_offset<=byte_offset+4; state<=ISSUE_HIGH;
                    end else state<=READ_LOW;
                end
                READ_LOW: if (dma_valid) begin
                    low<=dma_data; byte_offset<=byte_offset+4; state<=ISSUE_HIGH;
                end
                ISSUE_HIGH: if (!dma_wait) begin
                    if (dma_valid) begin
                        high<=dma_data[10:0]; byte_offset<=byte_offset+4; state<=VALIDATE;
                    end else state<=READ_HIGH;
                end
                READ_HIGH: if (dma_valid) begin
                    high<=dma_data[10:0]; byte_offset<=byte_offset+4; state<=VALIDATE;
                end
                VALIDATE: begin
                    if (right >= 320 || bottom >= 240 || right < left || bottom < top) begin
                        invalid<=1; done<=1; state<=IDLE;
                    end else begin
                        tile<=left[8:4]; row<=top;
                        row_address<=({5'b0,top} << 4) + ({5'b0,top} << 2);
                        state<=FILL;
                    end
                end
                FILL: begin
                    pixels<=pixels + {27'b0,span_end} - {27'b0,span_begin} + 1'b1;
                    if (tile != right[8:4]) tile<=tile+1'b1;
                    else if (row != bottom) begin
                        tile<=left[8:4]; row<=row+1'b1; row_address<=row_address+20;
                    end else if (remaining != 1) begin
                        remaining<=remaining-1'b1; state<=ISSUE_LOW;
                    end else begin
                        if (present) begin
                            request<=!request;
                        end
                        state<=IDLE; done<=1;
                    end
                end
                default: state<=IDLE;
            endcase
        end
    end

    always @(posedge video_clk) begin
        reset_meta<=reset; reset_sync<=reset_meta;
        if (reset_sync) begin
            request_meta<=0; request_sync<=0; request_ack<=0; front<=0;
            active_meta<=0; active_sync<=0;
            video_active<=0; video_de<=0; video_hs<=1; video_vs<=1;
            h<=0; v<=0; logical_x<=0; logical_y<=0;
            stretch_x<=0; stretch_y<=0; lane_out<=0; inside_picture<=0;
        end else begin
            request_meta<=request; request_sync<=request_meta;
            active_meta<=active_request; active_sync<=active_meta;
            if (!active_sync) video_active<=0;
            video_de <= h < 1024 && v < 768;
            video_hs <= !(h >= 1048 && h < 1184);
            video_vs <= !(v >= 771 && v < 777);
            inside_picture<=picture;
            lane_out<=logical_x[3:0];
            if (h == 1343) begin
                h<=0; logical_x<=0; stretch_x<=0;
                if (v == 805) begin
                    v<=0; logical_y<=0; stretch_y<=0;
                    if (request_sync != request_ack) begin
                        front<=!front; request_ack<=request_sync;
                        video_active<=active_sync;
                    end
                end else begin
                    v<=v+1'b1;
                    if (v >= 24 && v < 743) begin
                        if (stretch_y == 2) begin
                            stretch_y<=0; logical_y<=logical_y+1'b1;
                        end else stretch_y<=stretch_y+1'b1;
                    end
                end
            end else begin
                h<=h+1'b1;
                if (picture && h < 991) begin
                    if (stretch_x == 2) begin
                        stretch_x<=0; logical_x<=logical_x+1'b1;
                    end else stretch_x<=stretch_x+1'b1;
                end
            end
        end
    end
endmodule
