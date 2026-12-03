#define _LARGEFILE64_SOURCE
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#include "../../src/fpga_scanout.h"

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
    volatile uint32_t *rect = rect_map();
    if (!rect) return 1;
    uint32_t id = rect[RECT_ID];
    munmap((void *)rect, RECT_REGISTER_BYTES);
    if (id != 0x47584631u && id != 0x47584632u) {
        fprintf(stderr, "Expected the ENEB454 accelerator image\n");
        return 1;
    }

    volatile uint32_t *vfr = scanout_open();
    if (!vfr) return 1;
    int failure = scanout_start(vfr, RECT_FB_BASE);
    if (!failure)
        printf("Scanout started at %#x, %ux%u, %u samples\n",
               vfr[VFR_ADDRESS], vfr[VFR_WIDTH], vfr[VFR_HEIGHT], vfr[VFR_SAMPLES]);
    munmap((void *)vfr, RECT_REGISTER_BYTES);
    return failure;
}
