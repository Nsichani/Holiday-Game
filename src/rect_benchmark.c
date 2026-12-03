#define _LARGEFILE64_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include "fpga_rect.h"

enum { RECTS = 256, SAMPLES = 32, TEST_WIDTH = 512, TEST_HEIGHT = 384,
       LEFT = 256, TOP = 192 };

struct rectangle {
    unsigned x, y, w, h;
    uint32_t color;
};

static void cpu_draw(volatile uint32_t *frame, const struct rectangle *r)
{
    for (unsigned y = r->y; y < r->y + r->h; ++y) {
        volatile uint32_t *row = frame + y * RECT_WIDTH;
        for (unsigned x = r->x; x < r->x + r->w; ++x)
            row[x] = r->color;
    }
}

static int verify(volatile uint32_t *frame, const uint32_t *expected)
{
    uint64_t deadline = rect_now_ns() + 100000000u;
    do {
        unsigned y;
        for (y = 0; y < TEST_HEIGHT; ++y) {
            unsigned x;
            for (x = 0; x < TEST_WIDTH; ++x) {
                if (frame[(TOP + y) * RECT_WIDTH + LEFT + x] !=
                    expected[y * TEST_WIDTH + x]) break;
            }
            if (x != TEST_WIDTH) break;
        }
        if (y == TEST_HEIGHT) return 0;
    } while (rect_now_ns() < deadline);
    return -1;
}

static uint32_t next(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state;
}

static int probe_rectangle(volatile uint32_t *frame, volatile uint32_t *regs)
{
    enum { BORDER = 6, X = 512, Y = 384 };
    uint32_t before[BORDER][BORDER];
    for (unsigned y = 0; y < BORDER; ++y)
        for (unsigned x = 0; x < BORDER; ++x)
            before[y][x] = frame[(Y + y) * RECT_WIDTH + X + x];

    const uint32_t color = (before[1][1] ^ 0x00ffffffu) & 0x00ffffffu;
    if (rect_draw(regs, X + 1, Y + 1, BORDER - 2, BORDER - 2, color)) return -1;
    uint64_t deadline = rect_now_ns() + 100000000u;
    unsigned mismatches;
    do {
        mismatches = 0;
        for (unsigned y = 0; y < BORDER; ++y) {
            for (unsigned x = 0; x < BORDER; ++x) {
                uint32_t expected = before[y][x];
                if (x && y && x < BORDER - 1 && y < BORDER - 1) expected = color;
                if (frame[(Y + y) * RECT_WIDTH + X + x] != expected) ++mismatches;
            }
        }
    } while (mismatches && rect_now_ns() < deadline);
    for (unsigned y = 0; y < BORDER; ++y)
        for (unsigned x = 0; x < BORDER; ++x)
            frame[(Y + y) * RECT_WIDTH + X + x] = before[y][x];
    fprintf(stderr, "4x4 FPGA probe: pixels=%u cycles=%u readback mismatches=%u\n",
            regs[RECT_PIXELS], regs[RECT_CYCLES], mismatches);
    return mismatches ? -1 : 0;
}

int main(int argc, char **argv)
{
    int probe = argc == 2 && !strcmp(argv[1], "probe");
    int fpga = probe || (argc == 2 && !strcmp(argv[1], "fpga"));
    if (argc != 2 || (!fpga && strcmp(argv[1], "cpu"))) {
        fprintf(stderr, "Usage: %s cpu|fpga|probe\n", argv[0]);
        return 1;
    }

    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;
    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &fix) ||
        ioctl(fd, FBIOGET_VSCREENINFO, &var) || !rect_layout_valid(&fix, &var)) {
        fprintf(stderr, "Expected the verified DE10-Nano framebuffer layout\n");
        return 1;
    }
    volatile uint32_t *frame = mmap(NULL, RECT_PITCH * RECT_HEIGHT,
                                   PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (frame == MAP_FAILED) {
        perror("framebuffer mapping");
        return 1;
    }
    volatile uint32_t *regs = fpga ? rect_open() : NULL;
    if (fpga && !regs) {
        fprintf(stderr, "FPGA accelerator unavailable\n");
        return 1;
    }

    int probe_failed = fpga && probe_rectangle(frame, regs);
    if (probe || probe_failed) {
        munmap((void *)regs, RECT_REGISTER_BYTES);
        munmap((void *)frame, RECT_PITCH * RECT_HEIGHT);
        return probe_failed;
    }

    static uint32_t backup[TEST_WIDTH * TEST_HEIGHT];
    static uint32_t expected[TEST_WIDTH * TEST_HEIGHT];
    for (unsigned y = 0; y < TEST_HEIGHT; ++y)
        for (unsigned x = 0; x < TEST_WIDTH; ++x)
            backup[y * TEST_WIDTH + x] = frame[(TOP + y) * RECT_WIDTH + LEFT + x];

    puts("backend,sample,rectangles,pixels,render_ns,fpga_cycles,verified");
    int failed = 0;
    for (unsigned sample = 0; sample < SAMPLES && !failed; ++sample) {
        struct rectangle batch[RECTS] = {
            {LEFT, TOP, TEST_WIDTH, TEST_HEIGHT, 0x101010u + sample}
        };
        uint32_t seed = 454;
        unsigned pixels = 0;
        for (unsigned i = 1; i < RECTS; ++i) {
            unsigned w = 3 + next(&seed) % 61;
            unsigned h = 3 + next(&seed) % 45;
            unsigned x = LEFT + next(&seed) % (TEST_WIDTH - w + 1);
            unsigned y = TOP + next(&seed) % (TEST_HEIGHT - h + 1);
            uint32_t color = (next(&seed) ^ (sample << 16)) & 0xffffff;
            batch[i] = (struct rectangle){x, y, w, h, color};
        }
        for (unsigned i = 0; i < RECTS; ++i) {
            const struct rectangle *r = &batch[i];
            pixels += r->w * r->h;
            for (unsigned y = r->y - TOP; y < r->y - TOP + r->h; ++y)
                for (unsigned x = r->x - LEFT; x < r->x - LEFT + r->w; ++x)
                    expected[y * TEST_WIDTH + x] = r->color;
        }

        uint64_t cycles = 0;
        uint64_t start = rect_now_ns();
        for (unsigned i = 0; i < RECTS; ++i) {
            const struct rectangle *r = &batch[i];
            if (!fpga) {
                cpu_draw(frame, r);
            } else {
                if (rect_draw(regs, r->x, r->y, r->w, r->h, r->color)) {
                    failed = 1;
                    break;
                }
                cycles += regs[RECT_CYCLES];
            }
        }
        __sync_synchronize();
        uint64_t elapsed = rect_now_ns() - start;
        if (!failed && verify(frame, expected)) failed = 1;
        printf("%s,%u,%u,%u,%llu,%llu,%d\n", argv[1], sample, RECTS, pixels,
               (unsigned long long)elapsed, (unsigned long long)cycles, !failed);
    }

    if (!fpga || !(regs[RECT_STATUS] & 2)) {
        for (unsigned y = 0; y < TEST_HEIGHT; ++y)
            for (unsigned x = 0; x < TEST_WIDTH; ++x)
                frame[(TOP + y) * RECT_WIDTH + LEFT + x] = backup[y * TEST_WIDTH + x];
    }
    if (regs) munmap((void *)regs, RECT_REGISTER_BYTES);
    munmap((void *)frame, RECT_PITCH * RECT_HEIGHT);
    if (failed) fprintf(stderr, "Rectangle rendering or readback failed\n");
    return failed;
}
