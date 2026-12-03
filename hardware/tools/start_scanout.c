#define _LARGEFILE64_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../../src/fpga_rect.h"

enum {
    VFR_CONTROL = 0, VFR_STATUS = 1, VFR_BANK = 3,
    VFR_ADDRESS = 4, VFR_WORDS = 5, VFR_SAMPLES = 6,
    VFR_WIDTH = 8, VFR_HEIGHT = 9, VFR_INTERLACE = 10,
    VFR_PIXELS_PER_WORD = 4
};

int main(void)
{
    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;
    int fb = open("/dev/fb0", O_RDONLY);
    if (fb < 0 || ioctl(fb, FBIOGET_FSCREENINFO, &fix) ||
        ioctl(fb, FBIOGET_VSCREENINFO, &var) || !rect_layout_valid(&fix, &var)) {
        fprintf(stderr, "Unexpected framebuffer layout\n");
        return 1;
    }
    close(fb);
    volatile uint32_t *rect = rect_open();
    if (!rect) {
        fprintf(stderr, "Expected the ENEB454 accelerator image\n");
        return 1;
    }
    munmap((void *)rect, RECT_REGISTER_BYTES);

    int mem = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem < 0) {
        perror("Opening scanout registers");
        return 1;
    }
    volatile uint32_t *vfr = mmap64(NULL, RECT_REGISTER_BYTES,
                                  PROT_READ | PROT_WRITE, MAP_SHARED,
                                  mem, (off64_t)0xff231000u);
    close(mem);
    if (vfr == MAP_FAILED) {
        perror("Mapping scanout registers");
        return 1;
    }

    vfr[VFR_CONTROL] = 0;
    uint64_t deadline = rect_now_ns() + 500000000u;
    while (!(vfr[VFR_STATUS] & 1)) {
        if (rect_now_ns() >= deadline) {
            fprintf(stderr, "Scanout did not stop\n");
            munmap((void *)vfr, RECT_REGISTER_BYTES);
            return 1;
        }
    }

    const unsigned samples = RECT_WIDTH * RECT_HEIGHT;
    vfr[VFR_BANK] = 0;
    vfr[VFR_ADDRESS] = RECT_FB_BASE;
    vfr[VFR_WORDS] = samples / VFR_PIXELS_PER_WORD;
    vfr[VFR_SAMPLES] = samples;
    vfr[VFR_WIDTH] = RECT_WIDTH;
    vfr[VFR_HEIGHT] = RECT_HEIGHT;
    vfr[VFR_INTERLACE] = 0;
    vfr[VFR_CONTROL] = 1;
    deadline = rect_now_ns() + 500000000u;
    while (vfr[VFR_STATUS] & 1) {
        if (rect_now_ns() >= deadline) {
            fprintf(stderr, "Scanout did not start\n");
            munmap((void *)vfr, RECT_REGISTER_BYTES);
            return 1;
        }
    }

    printf("Scanout started at %#x, %ux%u, %u samples\n",
           vfr[VFR_ADDRESS], vfr[VFR_WIDTH], vfr[VFR_HEIGHT], vfr[VFR_SAMPLES]);
    munmap((void *)vfr, RECT_REGISTER_BYTES);
    return 0;
}
