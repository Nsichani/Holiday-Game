# Source excerpts for slides

These excerpts are from the source at the verified checkpoint. The architecture guide links the full routines.

## ARM command submission and completion

`src/fpga_rect.h`, lines 62–80.

```c
    regs[RECT_X] = x;
    regs[RECT_Y] = y;
    regs[RECT_W] = w;
    regs[RECT_H] = h;
    regs[RECT_COLOR] = color;
    regs[RECT_STATUS] = 1;

    /* Check the wall clock periodically to keep polling overhead bounded. */
    unsigned polls = 0;
    uint64_t deadline = 0;
    while ((regs[RECT_STATUS] & 6) != 4) {
        if (!(++polls & 255)) {
            uint64_t now = rect_now_ns();
            if (!deadline) deadline = now + 500000000u;
            else if (now >= deadline) return -1;
        }
    }
    return regs[RECT_PIXELS] == w * h ? 0 : -1;
}
```

## FPGA accepted-write raster loop

`hardware/gfx_rect_accel/gfx_rect_accel.v`, lines 63–74.

```verilog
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
```

## Present the completed FPGA frame

`src/holiday_fb.c`, lines 220–227.

```c
    if (rect_regs) {
        if (!rect_failed) {
            __sync_synchronize();
            memcpy(fb + RECT_FRAME_BYTES, fb, RECT_FRAME_BYTES);
            __sync_synchronize();
        }
        return;
    }
```
