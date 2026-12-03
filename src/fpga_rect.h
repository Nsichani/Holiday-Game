#ifndef ENEB454_FPGA_RECT_H
#define ENEB454_FPGA_RECT_H

#include <fcntl.h>
#include <linux/fb.h>
#include <stdint.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

enum {
    RECT_WIDTH = 1024, RECT_HEIGHT = 768, RECT_PITCH = 4096,
    RECT_FB_BASE = 0x3f000000, RECT_REGISTER_BYTES = 4096,
};

enum {
    RECT_ID = 0, RECT_STATUS, RECT_BASE, RECT_X, RECT_Y, RECT_W, RECT_H,
    RECT_COLOR, RECT_STRIDE, RECT_CYCLES, RECT_PIXELS
};

static uint64_t rect_now_ns(void)
{
    struct timespec time;
    clock_gettime(CLOCK_MONOTONIC, &time);
    return (uint64_t)time.tv_sec * 1000000000u + time.tv_nsec;
}

static int rect_layout_valid(const struct fb_fix_screeninfo *fix,
                             const struct fb_var_screeninfo *var)
{
    return fix->smem_start == RECT_FB_BASE && fix->line_length == RECT_PITCH &&
           fix->smem_len >= RECT_PITCH * RECT_HEIGHT &&
           fix->type == FB_TYPE_PACKED_PIXELS && fix->visual == FB_VISUAL_TRUECOLOR &&
           var->xres == RECT_WIDTH && var->yres == RECT_HEIGHT &&
           var->bits_per_pixel == 32 && !var->xoffset && !var->yoffset;
}

static inline volatile uint32_t *rect_map(void)
{
    int mem = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem < 0) return NULL;
    volatile uint32_t *regs = mmap64(NULL, RECT_REGISTER_BYTES,
                                 PROT_READ | PROT_WRITE, MAP_SHARED, mem,
                                 (off64_t)0xff232000u);
    close(mem);
    return regs == MAP_FAILED ? NULL : regs;
}

static volatile uint32_t *rect_open(void)
{
    volatile uint32_t *regs = rect_map();
    if (!regs) return NULL;
    if (regs[RECT_ID] != 0x47584631u || regs[RECT_STRIDE] != RECT_PITCH ||
        (regs[RECT_STATUS] & 2)) {
        munmap((void *)regs, RECT_REGISTER_BYTES);
        return NULL;
    }
    regs[RECT_BASE] = RECT_FB_BASE;
    return regs;
}

static int rect_draw(volatile uint32_t *regs, unsigned x, unsigned y,
                     unsigned w, unsigned h, uint32_t color)
{
    if (!w || !h || x >= RECT_WIDTH || y >= RECT_HEIGHT ||
        w > RECT_WIDTH - x || h > RECT_HEIGHT - y) return -1;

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
#endif
