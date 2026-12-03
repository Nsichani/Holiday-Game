#define _LARGEFILE64_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include "../../src/fpga_rect.h"

enum { WIDTH = 320, HEIGHT = 240, SCALE = 3, FRAME_BYTES = RECT_PITCH * RECT_HEIGHT };

int main(int argc, char **argv)
{
    if (argc != 3 || (strcmp(argv[1], "cpu") && strcmp(argv[1], "fpga"))) return 2;
    char *end;
    long count = strtol(argv[2], &end, 10);
    if (*end || count < 1 || count > 120) return 2;
    unsigned offset = strcmp(argv[1], "fpga") ? 0 : FRAME_BYTES;
    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;
    int fd = open("/dev/fb0", O_RDONLY);
    if (fd < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &fix) ||
        ioctl(fd, FBIOGET_VSCREENINFO, &var) || !rect_layout_valid(&fix, &var) ||
        fix.smem_len < offset + FRAME_BYTES ||
        var.red.offset != 16 || var.green.offset != 8 || var.blue.offset != 0 ||
        var.red.length != 8 || var.green.length != 8 || var.blue.length != 8) {
        fprintf(stderr, "Expected the verified DE10-Nano XRGB8888 framebuffer\n");
        return 1;
    }
    const volatile uint32_t *frame = mmap(NULL, FRAME_BYTES, PROT_READ, MAP_SHARED, fd, offset);
    close(fd);
    if (frame == MAP_FAILED) {
        perror("Mapping framebuffer for capture");
        return 1;
    }

    const unsigned left = (RECT_WIDTH - WIDTH * SCALE) / 2;
    const unsigned top = (RECT_HEIGHT - HEIGHT * SCALE) / 2;
    unsigned char pixels[HEIGHT][WIDTH];
    for (long i = 0; i < count; ++i) {
        for (unsigned y = 0; y < HEIGHT; ++y) {
            const volatile uint32_t *row = frame + (top + y * SCALE + 1) * RECT_WIDTH + left;
            for (unsigned x = 0; x < WIDTH; ++x) {
                uint32_t rgb = row[x * SCALE + 1];
                pixels[y][x] = ((rgb >> 16) & 0xe0) | ((rgb >> 11) & 0x1c) | ((rgb >> 6) & 3);
            }
        }
        if (fwrite(pixels, sizeof pixels, 1, stdout) != 1 || fflush(stdout)) return 1;
        if (i + 1 < count) usleep(110000);
    }
    return munmap((void *)frame, FRAME_BYTES) != 0;
}
