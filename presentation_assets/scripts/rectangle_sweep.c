#define _LARGEFILE64_SOURCE
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include "../../src/fpga_rect.h"

enum { WARMUP = 5, SAMPLES = 60, MAX_COMMANDS = 2000 };
struct workload { const char *series; unsigned w, h, count; };
struct command { unsigned x, y; uint32_t color; };
static uint32_t expected[RECT_WIDTH * RECT_HEIGHT];
static uint32_t backup[RECT_WIDTH * RECT_HEIGHT];
static struct command batch[MAX_COMMANDS];

static uint64_t process_ns(void)
{
    struct timespec value;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &value);
    return (uint64_t)value.tv_sec * 1000000000u + value.tv_nsec;
}

static uint32_t random_word(uint32_t *seed)
{
    *seed ^= *seed << 13;
    *seed ^= *seed >> 17;
    *seed ^= *seed << 5;
    return *seed;
}

static void draw_cpu(volatile uint32_t *frame, unsigned pitch,
                     const struct workload *work, struct command cmd)
{
    for (unsigned y = cmd.y; y < cmd.y + work->h; ++y)
        for (unsigned x = cmd.x; x < cmd.x + work->w; ++x)
            frame[y * pitch + x] = cmd.color;
}

static int timed_rect(volatile uint32_t *regs, const struct workload *work,
                      struct command cmd, uint64_t *submit, uint64_t *poll)
{
    uint64_t start = rect_now_ns();
    regs[RECT_X] = cmd.x;
    regs[RECT_Y] = cmd.y;
    regs[RECT_W] = work->w;
    regs[RECT_H] = work->h;
    regs[RECT_COLOR] = cmd.color;
    regs[RECT_STATUS] = 1;
    uint64_t submitted = rect_now_ns();
    *submit += submitted - start;
    unsigned polls = 0;
    while ((regs[RECT_STATUS] & 6) != 4) {
        if (!(++polls & 255) && rect_now_ns() - submitted > 500000000u)
            return -1;
    }
    *poll += rect_now_ns() - submitted;
    return regs[RECT_PIXELS] == work->w * work->h ? 0 : -1;
}

static int run(const struct workload *work, volatile uint32_t *frame,
               volatile uint32_t *regs, int instrument)
{
    const unsigned area = RECT_WIDTH * RECT_HEIGHT;
    for (int sample = -WARMUP; sample < SAMPLES; ++sample) {
        uint32_t seed = 454u + (unsigned)(sample + WARMUP) * 809u;
        for (unsigned i = 0; i < work->count; ++i) {
            batch[i].x = random_word(&seed) % (RECT_WIDTH - work->w + 1);
            batch[i].y = random_word(&seed) % (RECT_HEIGHT - work->h + 1);
            batch[i].color = random_word(&seed) & 0xffffff;
        }
        memcpy(expected, backup, sizeof expected);
        for (unsigned i = 0; i < work->count; ++i)
            draw_cpu(expected, RECT_WIDTH, work, batch[i]);

        uint64_t cycles = 0, submit = 0, poll = 0;
        uint64_t cpu = process_ns(), start = rect_now_ns();
        for (unsigned i = 0; i < work->count; ++i) {
            struct command cmd = batch[i];
            if (!regs) {
                draw_cpu(frame, RECT_WIDTH, work, cmd);
            } else {
                int error = instrument ? timed_rect(regs, work, cmd, &submit, &poll) :
                    rect_draw(regs, cmd.x, cmd.y, work->w, work->h, cmd.color);
                if (error) return -1;
                cycles += regs[RECT_CYCLES];
            }
        }
        __sync_synchronize();
        uint64_t wall = rect_now_ns() - start;
        cpu = process_ns() - cpu;

        unsigned mismatch = 0;
        for (unsigned i = 0; i < area; ++i) {
            if (frame[i] != expected[i]) ++mismatch;
            frame[i] = backup[i];
        }
        if (sample >= 0 || mismatch)
            printf("%s,%s,%u,%u,%u,%d,%u,%" PRIu64 ",%" PRIu64
                   ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%u\n",
                   regs ? "fpga" : "cpu", work->series, work->w, work->h,
                   work->count, sample, work->w * work->h * work->count,
                   wall, cpu, cycles, submit, poll, mismatch);
        if (mismatch) return -1;
    }
    return 0;
}

int main(int argc, char **argv)
{
    int instrument = argc == 2 && !strcmp(argv[1], "overhead");
    int fpga = argc == 2 && (!strcmp(argv[1], "fpga") || instrument);
    if (argc != 2 || (!fpga && strcmp(argv[1], "cpu"))) return 2;

    struct fb_fix_screeninfo fix;
    struct fb_var_screeninfo var;
    int fd = open("/dev/fb0", O_RDWR);
    if (fd < 0 || ioctl(fd, FBIOGET_FSCREENINFO, &fix) ||
        ioctl(fd, FBIOGET_VSCREENINFO, &var) || !rect_layout_valid(&fix, &var))
        return 1;
    volatile uint32_t *frame = mmap(NULL, RECT_HEIGHT * RECT_PITCH,
                                   PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    close(fd);
    if (frame == MAP_FAILED) return 1;
    volatile uint32_t *regs = fpga ? rect_open() : NULL;
    if (fpga && !regs) return 1;
    for (unsigned i = 0; i < RECT_WIDTH * RECT_HEIGHT; ++i) backup[i] = frame[i];
    const struct workload suite[] = {
        {"size",8,8,10}, {"size",16,16,10}, {"size",32,32,10},
        {"size",64,64,10}, {"size",128,128,10}, {"size",256,256,10},
        {"size",1024,768,10},
        {"count",8,8,10}, {"count",8,8,100}, {"count",8,8,500},
        {"count",8,8,1000}, {"count",8,8,2000},
    };
    const struct workload probes[] = {
        {"overhead",1,1,1000}, {"overhead",8,8,1000}, {"overhead",256,256,10}
    };
    puts("backend,series,width,height,rectangles,sample,pixels,wall_ns,process_cpu_ns,fpga_cycles,submit_ns,poll_window_ns,mismatched_pixels");
    const struct workload *work = instrument ? probes : suite;
    unsigned count = instrument ? sizeof probes / sizeof *probes : sizeof suite / sizeof *suite;
    for (unsigned i = 0; i < count; ++i)
        if (run(&work[i], frame, regs, instrument)) {
            fprintf(stderr, "Validation failed for %ux%u x%u\n", work[i].w, work[i].h, work[i].count);
            return 1;
        }
    return 0;
}
