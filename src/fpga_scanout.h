#ifndef ENEB454_FPGA_SCANOUT_H
#define ENEB454_FPGA_SCANOUT_H

#include <stdio.h>
#include "fpga_rect.h"

enum {
    RECT_FRAME_BYTES = RECT_PITCH * RECT_HEIGHT,
    RECT_PRESENT_BASE = RECT_FB_BASE + RECT_FRAME_BYTES
};

enum {
    VFR_CONTROL = 0, VFR_STATUS = 1, VFR_BANK = 3,
    VFR_ADDRESS = 4, VFR_WORDS = 5, VFR_SAMPLES = 6,
    VFR_WIDTH = 8, VFR_HEIGHT = 9, VFR_INTERLACE = 10,
    VFR_PIXELS_PER_WORD = 4
};

static volatile uint32_t *scanout_open(void)
{
    int mem = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem < 0) {
        perror("Opening scanout registers");
        return NULL;
    }
    volatile uint32_t *vfr = mmap64(NULL, RECT_REGISTER_BYTES,
                                  PROT_READ | PROT_WRITE, MAP_SHARED,
                                  mem, (off64_t)0xff231000u);
    close(mem);
    if (vfr == MAP_FAILED) {
        perror("Mapping scanout registers");
        return NULL;
    }

    return vfr;
}

static int scanout_start(volatile uint32_t *vfr, uint32_t base)
{
    if (base != RECT_FB_BASE && base != RECT_PRESENT_BASE) return 1;
    vfr[VFR_CONTROL] = 0;
    uint64_t deadline = rect_now_ns() + 500000000u;
    while (vfr[VFR_STATUS] & 1) {
        if (rect_now_ns() >= deadline) {
            fprintf(stderr, "Scanout did not stop\n");
            return 1;
        }
    }

    const unsigned samples = RECT_WIDTH * RECT_HEIGHT;
    vfr[VFR_BANK] = 0;
    vfr[VFR_ADDRESS] = base;
    vfr[VFR_WORDS] = samples / VFR_PIXELS_PER_WORD;
    vfr[VFR_SAMPLES] = samples;
    vfr[VFR_WIDTH] = RECT_WIDTH;
    vfr[VFR_HEIGHT] = RECT_HEIGHT;
    vfr[VFR_INTERLACE] = 0;
    vfr[VFR_CONTROL] = 1;
    deadline = rect_now_ns() + 500000000u;
    while (!(vfr[VFR_STATUS] & 1)) {
        if (rect_now_ns() >= deadline) {
            fprintf(stderr, "Scanout did not start\n");
            return 1;
        }
    }

    return vfr[VFR_ADDRESS] != base;
}
#endif
