// Runs the production scene construction without touching the framebuffer or FPGA.
#define _LARGEFILE64_SOURCE
#include "../../src/fpga_batch.h"
#define batch_submit model_submit
static int model_submit(struct fpga_batch_client *client, int present);
#define main holiday_interactive
#include "../../src/holiday_fb.c"
#undef main
#undef batch_submit

#include "scene_fixture.h"

static uint8_t replay[240][320];
static unsigned raster_cycles, commands;
static int write_vectors;

static int model_submit(struct fpga_batch_client *client, int present)
{
    (void)present;
    commands = client->count;
    raster_cycles = 0;
    memset(replay, 0x5a, sizeof replay);
    for (unsigned i = 0; i < commands; ++i) {
        uint32_t low = client->words[i*2], high = client->words[i*2+1];
        unsigned left = low & 511, top = (low >> 9) & 255;
        unsigned right = (low >> 17) & 511;
        unsigned bottom = (low >> 26) + ((high & 3) << 6);
        unsigned color = (high >> 2) & 255;
        if (left > right || right >= 320 || top > bottom || bottom >= 240) return 1;
        for (unsigned y = top; y <= bottom; ++y)
            memset(&replay[y][left], color, right-left+1);
        raster_cycles += (bottom-top+1) * (right/16-left/16+1);
    }
    if (write_vectors) {
        FILE *stream = fopen("game-command-words.hex", "w");
        FILE *pixels = fopen("game-reference-pixels.hex", "w");
        if (!stream || !pixels) {
            if (stream) fclose(stream);
            if (pixels) fclose(pixels);
            return 1;
        }
        for (unsigned i = 0; i < commands * 2; ++i)
            fprintf(stream, "%08x\n", client->words[i]);
        for (unsigned y = 0; y < 240; ++y)
            for (unsigned x = 0; x < 320; ++x)
                fprintf(pixels, "%02x\n", canvas[y][x]);
        fclose(stream);
        fclose(pixels);
    }
    client->count = 0;
    return memcmp(replay, canvas, sizeof replay) != 0;
}

int main(int argc, char **argv)
{
    if (argc > 2 || (argc == 2 && strcmp(argv[1], "--vectors"))) return 2;
    int export_vectors = argc == 2;
    screen_x = 320; screen_y = 240;
    render_only = 1;
    fprintf(stderr, "Checking packed game commands against logical CPU pixels\n");
    puts("kind,theme,enemies,frame,commands,span_cycles,model_ms_ddr8,model_ms_ddr16,model_ms_ddr32");
    for (int which = 0; which < THEME_COUNT; ++which) {
        theme = which;
        for (unsigned enemies = 0; enemies <= 24; enemies += 8) {
            for (unsigned frame = 0; frame < 12; ++frame) {
                use_batch = 0;
                prepare_scene(enemies, frame);
                drawScreen(80 + frame*2, 120, 1, 0);
                use_batch = 1;
                write_vectors = export_vectors && theme == HALLOWEEN && enemies == 8 && frame == 0;
                prepare_scene(enemies, frame);
                drawScreen(80 + frame*2, 120, 1, 0);
                if (rect_failed) {
                    fprintf(stderr, "Replay mismatch for theme=%s enemies=%u frame=%u\n",
                            themes[theme].key, enemies, frame);
                    return 1;
                }
                printf("MODEL,%s,%u,%u,%u,%u,%.6f,%.6f,%.6f\n", themes[theme].key,
                       enemies, frame, commands, raster_cycles,
                       (raster_cycles + 17*commands)/50000.0,
                       (raster_cycles + 33*commands)/50000.0,
                       (raster_cycles + 65*commands)/50000.0);
            }
        }
    }
    fprintf(stderr, "PASS: 192 matched scenes\n");
    return 0;
}
