// Measures the shared production draw path with deterministic game scenes.
#define main holiday_interactive
#include "../../src/holiday_fb.c"
#undef main

#include <inttypes.h>

static uint64_t cpu_ns(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return (uint64_t)ts.tv_sec * 1000000000u + ts.tv_nsec;
}

static void prepare_scene(unsigned enemies, unsigned frame)
{
    for (unsigned i = 0; i < MAX_ZOMBIES; ++i) {
        zombie_alive[i] = i < enemies;
        zx[i] = 25 + (i*43 + frame) % 270;
        zy[i] = 55 + (i*37 + frame*2) % 155;
    }
    for (unsigned i = 0; i < MAX_BULLETS; ++i) {
        bullet_alive[i] = i < enemies / 2;
        bx[i] = 70 + (i*37 + frame*3) % 180;
        by[i] = 60 + (i*35) % 130;
        bdx[i] = 1;
        bdy[i] = 0;
    }
    last_hit = getTime() - 5000;
    ammo = MAGAZINE_SIZE - (frame % MAGAZINE_SIZE);
}

static int verify_batch(unsigned enemies)
{
    if (batch.regs[BATCH_STATUS] & 2) return 1;
    use_batch = 0;
    prepare_scene(enemies, 3);
    drawScreen(86, 120, 1, 0);
    use_batch = 1;
    prepare_scene(enemies, 3);
    drawScreen(86, 120, 1, 0);
    if (stop) return 1;
    for (unsigned y = 0; y < 240; ++y) {
        for (unsigned x = 0; x < 320; ++x) {
            batch.regs[BATCH_INSPECT] = y*320 + x;
            (void)batch.regs[BATCH_STATUS]; /* BRAM synchronous read latency. */
            if (batch.regs[BATCH_INSPECT] != canvas[y][x]) {
                fprintf(stderr, "Pixel mismatch at %u,%u\n", x, y);
                return 1;
            }
        }
    }
    return 0;
}

static int wait_previous_flip(void)
{
    uint64_t deadline = rect_now_ns() + 1000000000u;
    while (batch.regs[BATCH_STATUS] & 16) {
        if (rect_now_ns() >= deadline) return 1;
        usleep(500);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 3 || (strcmp(argv[1], "cpu") && strcmp(argv[1], "fpga-batch")) ||
        (strcmp(argv[2], "logical") && strcmp(argv[2], "display") && strcmp(argv[2], "ready"))) {
        fprintf(stderr, "Usage: %s cpu|fpga-batch logical|display|ready\n", argv[0]);
        return 2;
    }
    int batch_mode = !strcmp(argv[1], "fpga-batch");
    int logical = !strcmp(argv[2], "logical");
    int ready = !strcmp(argv[2], "ready");
    if (fb_init()) return 1;
    if (batch_mode && (!batch_framebuffer_valid(&fi, &vi) || batch_open(&batch))) {
        fprintf(stderr, "Could not open the batch renderer\n");
        return 1;
    }
    printf("backend,target,theme,enemies,sample,wall_ns,cpu_ns,cycles,pixels,irq_events,prior_flip_wait_ns\n");
    for (int which = 0; which < THEME_COUNT; ++which) {
        theme = which;
        for (unsigned enemies = 0; enemies <= 24; enemies += 8) {
            use_batch = batch_mode;
            render_only = 1;
            if (batch_mode && verify_batch(enemies)) { stop = 1; goto cleanup; }
            render_only = logical;
            for (int sample = -5; sample < 60; ++sample) {
                unsigned frame = sample + 5;
                prepare_scene(enemies, frame);
                uint64_t prior_wait = 0;
                if (batch_mode && ready) {
                    uint64_t prior = rect_now_ns();
                    if (wait_previous_flip()) { stop = 1; goto cleanup; }
                    prior_wait = rect_now_ns() - prior;
                }
                unsigned events = batch.events;
                uint64_t cpu_start = cpu_ns(), start = rect_now_ns();
                drawScreen(80 + frame*2, 120, 1, 0);
                uint64_t wall = rect_now_ns() - start, cpu = cpu_ns() - cpu_start;
                if (stop) goto cleanup;
                if (sample >= 0) {
                    uint32_t cycles = batch_mode ? batch.regs[BATCH_CYCLES] : 0;
                    uint32_t pixels = batch_mode ? batch.regs[BATCH_PIXELS] : 0;
                    printf("%s,%s,%s,%u,%d,%" PRIu64 ",%" PRIu64 ",%" PRIu32 ",%" PRIu32 ",%u,%" PRIu64 "\n",
                           argv[1], argv[2], themes[theme].key, enemies, sample, wall, cpu,
                           cycles, pixels, batch.events-events, prior_wait);
                }
            }
        }
    }

cleanup:
    if (batch_mode) batch_close(&batch);
    munmap(fb, fi.smem_len);
    close(fd);
    return stop ? 1 : 0;
}
