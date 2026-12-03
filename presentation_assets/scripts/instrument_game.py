#!/usr/bin/env python3
"""Generate a measurement-only build from the unchanged game source."""
import argparse
from pathlib import Path

parser = argparse.ArgumentParser()
parser.add_argument("source", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
source = args.source.read_text()


def replace(old, new):
    global source
    if source.count(old) != 1:
        raise ValueError(f"Expected one production source anchor: {old!r}")
    source = source.replace(old, new)


replace("static FILE *graphics_metrics = NULL;", """static FILE *graphics_metrics = NULL;
static double frame_cpu_start, game_cpu_start, present_ms;
static unsigned long frame_hw_commands, frame_hw_pixels;
static unsigned long long frame_hw_cycles;
static double process_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
}""")
replace('active_bullets\\n");',
        'active_bullets,render_cpu_ms,present_wall_ms,hw_commands,hw_pixels,hw_cycles,process_cpu_elapsed_ms\\n");')
replace("    graphics_metrics_start_ms = graphics_monotonic_ms();",
        "    graphics_metrics_start_ms = graphics_monotonic_ms();\n    game_cpu_start = process_ms();")
replace('%lu,%lu,%d,%d\\n",',
        '%lu,%lu,%d,%d,%.6f,%.6f,%lu,%lu,%llu,%.6f\\n",')
replace("before_lines, zombies, bullets);",
        """before_lines, zombies, bullets,
        process_ms() - frame_cpu_start, present_ms, frame_hw_commands,
        frame_hw_pixels, frame_hw_cycles, process_ms() - game_cpu_start);""")
replace("            stop = 1;\n        }\n        return;",
        """            stop = 1;
        } else if (graphics_metrics && !rect_failed) {
            ++frame_hw_commands;
            frame_hw_pixels += rect_regs[RECT_PIXELS];
            frame_hw_cycles += rect_regs[RECT_CYCLES];
        }
        return;""")
replace("        started = graphics_monotonic_ms();",
        """        frame_cpu_start = process_ms();
        frame_hw_commands = frame_hw_pixels = frame_hw_cycles = 0;
        started = graphics_monotonic_ms();""")
replace("    fb_sync();\n    graphics_metrics_frame",
        """    double present_start = graphics_monotonic_ms();
    fb_sync();
    present_ms = graphics_monotonic_ms() - present_start;
    graphics_metrics_frame""")
replace("    srand((unsigned int)time(NULL));", "    srand(454u);")
replace("    do {\n        retry = 0;", """    if (getenv("ENEB454_FIXED_SCENE")) {
        resetGame(&x, &y);
        for (int frame = 0; frame < 65 && !stop; ++frame) {
            for (int i = 0; i < MAX_ZOMBIES; ++i) {
                zombie_alive[i] = i < 12;
                zx[i] = 25 + (i * 43 + frame) % 270;
                zy[i] = 55 + (i * 37 + frame * 2) % 155;
            }
            for (int i = 0; i < MAX_BULLETS; ++i) {
                bullet_alive[i] = i < 4;
                bx[i] = 70 + (i * 37 + frame * 3) % 180;
                by[i] = 60 + i * 35;
            }
            drawScreen(80 + frame * 2, 120, 1, 0);
        }
        if (!rect_failed) {
            uint32_t digest = 2166136261u;
            for (int row = 0; row < screen_y * scale; ++row) {
                const unsigned char *pixel = fb + (offset_y + row) * fi.line_length + offset_x * 4;
                for (int byte = 0; byte < screen_x * scale * 4; ++byte)
                    digest = (digest ^ pixel[byte]) * 16777619u;
            }
            printf("Fixed scene final canvas FNV-1a: %08x\\n", (unsigned)digest);
        }
        goto finish;
    }

    do {
        retry = 0;""")
if "\nfinish:\n" not in source:
    replace("    restoreKeyboard();\n    if (scanout)", "finish:\n    restoreKeyboard();\n    if (scanout)")
args.output.write_text(source)
