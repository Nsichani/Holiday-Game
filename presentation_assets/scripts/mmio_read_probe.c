#define _LARGEFILE64_SOURCE
#include <inttypes.h>
#include <stdio.h>
#include "../../src/fpga_rect.h"

enum { READS = 10000, WARMUP = 5, SAMPLES = 60 };

static uint64_t measure(volatile uint32_t *reg, uint32_t *value)
{
    uint32_t bits = 0;
    uint64_t start = rect_now_ns();
    for (unsigned i = 0; i < READS; ++i)
        bits |= *reg;
    uint64_t wall = rect_now_ns() - start;
    *value = bits;
    return wall;
}

int main(void)
{
    volatile uint32_t *regs = rect_open();
    if (!regs || (regs[RECT_STATUS] & 2)) {
        fprintf(stderr, "Expected an idle verified accelerator\n");
        return 1;
    }
    volatile uint32_t local = regs[RECT_STATUS];
    const uint32_t idle_status = local;
    puts("sample,reads,host_memory_ns,mmio_status_ns,status_bits");
    for (int i = -WARMUP; i < SAMPLES; ++i) {
        uint32_t ram_bits, mmio_bits;
        uint64_t ram_ns, mmio_ns;
        if (i % 2) {
            ram_ns = measure(&local, &ram_bits);
            mmio_ns = measure(regs + RECT_STATUS, &mmio_bits);
        } else {
            mmio_ns = measure(regs + RECT_STATUS, &mmio_bits);
            ram_ns = measure(&local, &ram_bits);
        }
        if (mmio_bits != idle_status || ram_bits != idle_status ||
            regs[RECT_STATUS] != idle_status) {
            fprintf(stderr, "Accelerator state changed during idle probe\n");
            return 1;
        }
        if (i >= 0)
            printf("%d,%d,%" PRIu64 ",%" PRIu64 ",%" PRIu32 "\n",
                   i, READS, ram_ns, mmio_ns, mmio_bits);
    }
    return munmap((void *)regs, RECT_REGISTER_BYTES) != 0;
}
