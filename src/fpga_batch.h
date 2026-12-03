#ifndef ENEB454_FPGA_BATCH_H
#define ENEB454_FPGA_BATCH_H

#include <errno.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include "fpga_rect.h"

enum {
    BATCH_ID, BATCH_STATUS, BATCH_COUNT, BATCH_CYCLES, BATCH_PIXELS, BATCH_INSPECT,
    BATCH_LIMIT = 8192, BATCH_BYTES = BATCH_LIMIT * 8
};

struct fpga_batch_client {
    volatile uint32_t *regs;
    uint32_t *upload;
    int irq;
    unsigned count, events;
#ifdef ENEB454_BATCH_METRICS
    uint64_t upload_ns, completion_wait_ns;
#endif
    uint32_t words[BATCH_LIMIT * 2];
};

static int batch_framebuffer_valid(const struct fb_fix_screeninfo *fix,
                                   const struct fb_var_screeninfo *var)
{
    return rect_layout_valid(fix, var) && var->red.offset == 16 &&
           var->green.offset == 8 && var->blue.offset == 0 &&
           var->red.length == 8 && var->green.length == 8 &&
           var->blue.length == 8 && !var->transp.length;
}

static int batch_memory_reserved(void)
{
    char command_line[1024];
    FILE *file = fopen("/proc/cmdline", "r");
    if (!file) return 0;
    char *line = fgets(command_line, sizeof(command_line), file);
    fclose(file);
    return line && strstr(line, "mem=0x3F000000 ") &&
           strstr(line, "memmap=16M$0x3F000000 ");
}

static void batch_close(struct fpga_batch_client *batch)
{
    if (batch->regs) {
        batch->regs[BATCH_STATUS] = 8;
        munmap((void *)batch->regs, RECT_REGISTER_BYTES);
    }
    if (batch->upload) munmap(batch->upload, BATCH_BYTES);
    if (batch->irq >= 0) close(batch->irq);
}

static int batch_open(struct fpga_batch_client *batch)
{
    batch->irq = -1;
    if (!batch_memory_reserved()) return -1;
    int event = open("/dev/gfx-batch", O_RDONLY | O_NONBLOCK);
    if (event < 0) return -1;
    int mem = open("/dev/mem", O_RDWR | O_SYNC);
    if (mem < 0) {
        close(event);
        return -1;
    }
    void *regs = mmap64(NULL, RECT_REGISTER_BYTES, PROT_READ | PROT_WRITE,
                        MAP_SHARED, mem, (off64_t)0xff232000u);
    void *upload = mmap64(NULL, BATCH_BYTES, PROT_READ | PROT_WRITE,
                          MAP_SHARED, mem, (off64_t)0x3f800000u);
    close(mem);
    if (regs == MAP_FAILED || upload == MAP_FAILED ||
        ((volatile uint32_t *)regs)[BATCH_ID] != 0x47584632u ||
        (((volatile uint32_t *)regs)[BATCH_STATUS] & 2)) {
        if (regs != MAP_FAILED) munmap(regs, RECT_REGISTER_BYTES);
        if (upload != MAP_FAILED) munmap(upload, BATCH_BYTES);
        close(event);
        return -1;
    }
    unsigned stale;
    (void)read(event, &stale, sizeof(stale));
    batch->irq = event;
    batch->regs = regs;
    batch->upload = upload;
    return 0;
}

static int batch_push(struct fpga_batch_client *batch, unsigned left, unsigned top,
                      unsigned right, unsigned bottom, unsigned color)
{
    if (left > right || right >= 320 || top > bottom || bottom >= 240 ||
        color > 255 || batch->count == BATCH_LIMIT) return -1;
    uint32_t *words = &batch->words[batch->count++ * 2];
    words[0] = left | (top << 9) | (right << 17) | (bottom << 26);
    words[1] = (bottom >> 6) | (color << 2);
    return 0;
}

static int batch_submit(struct fpga_batch_client *batch, int present)
{
    if (!batch->count) return -1;
#ifdef ENEB454_BATCH_METRICS
    uint64_t submit_start = rect_now_ns();
#endif
    /* Finish non-cacheable or write-combined DDR stores before the FPGA doorbell. */
    memcpy(batch->upload, batch->words, batch->count * 8);
#if defined(__arm__)
    __asm__ volatile("dsb sy" ::: "memory");
#else
    __sync_synchronize();
#endif
    batch->regs[BATCH_COUNT] = batch->count;
    batch->regs[BATCH_STATUS] = present ? 3 : 1;
#ifdef ENEB454_BATCH_METRICS
    uint64_t submitted = rect_now_ns();
    batch->upload_ns = submitted - submit_start;
#endif
    batch->count = 0;

    struct pollfd irq = {.fd = batch->irq, .events = POLLIN};
    uint64_t deadline = rect_now_ns() + 1000000000u;
    for (;;) {
        uint64_t now = rect_now_ns();
        if (now >= deadline) return -1;
        int status = poll(&irq, 1, (deadline - now + 999999) / 1000000);
        if (status < 0 && errno == EINTR) continue;
        if (status <= 0 || !(irq.revents & POLLIN)) return -1;
        unsigned events;
        if (read(batch->irq, &events, sizeof events) != sizeof events || events != 1)
            return -1;
        batch->events += events;
#ifdef ENEB454_BATCH_METRICS
        batch->completion_wait_ns = rect_now_ns() - submitted;
#endif
        return (batch->regs[BATCH_STATUS] & 0x0a) ? -1 : 0;
    }
}
#endif
