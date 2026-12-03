#define _LARGEFILE64_SOURCE
/*
 * Holiday Survival - Halloween Mode
 * Reconstructed from the working project developed in this chat.
 * NOTE: This is NOT a byte-for-byte copy of the latest file on the DE10-Nano.
 * Uses the existing /dev/video pixel/box/line/clear/sync interface.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <ctype.h>
#include <termios.h>
#include <signal.h>
#include <sys/time.h>
#include <time.h>

#define MAX_ZOMBIES 24
#define MAX_BULLETS 12
#define MAGAZINE_SIZE 12
#define BULLET_SPEED 4
#define RELOAD_TIME 2000
#define ZOMBIE_DELAY 180

int fd, screen_x, screen_y;
char command[128];
struct termios old_terminal;
int terminal_changed = 0;
volatile sig_atomic_t stop = 0;

int zx[MAX_ZOMBIES], zy[MAX_ZOMBIES], zombie_alive[MAX_ZOMBIES];
int bx[MAX_BULLETS], by[MAX_BULLETS];
int bdx[MAX_BULLETS], bdy[MAX_BULLETS], bullet_alive[MAX_BULLETS];
int ammo = MAGAZINE_SIZE, reloading = 0, kills = 0, lives = 5;
long reload_start = 0, last_hit = 0, game_start = 0;

static FILE *graphics_metrics = NULL;
static unsigned long graphics_frame_index = 0;
static unsigned long graphics_box_calls = 0;
static unsigned long graphics_line_calls = 0;
static double graphics_metrics_start_ms = 0;

static double graphics_monotonic_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (double)ts.tv_sec * 1000.0 + (double)ts.tv_nsec / 1000000.0;
}
static void graphics_metrics_close(void) {
    if (graphics_metrics) {
        fflush(graphics_metrics);
        fclose(graphics_metrics);
        graphics_metrics = NULL;
    }
}
static void graphics_metrics_open(void) {
    const char *filename = getenv("HALLOWEEN_METRICS_CSV");
    if (!filename || !filename[0]) return;
    graphics_metrics = fopen(filename, "w");
    if (!graphics_metrics) { perror("HALLOWEEN_METRICS_CSV"); return; }
    fprintf(graphics_metrics, "frame,elapsed_ms,render_wall_ms,box_commands,line_commands,alive_zombies,active_bullets\n");
    graphics_metrics_start_ms = graphics_monotonic_ms();
    atexit(graphics_metrics_close);
}
static void graphics_metrics_frame(double start, unsigned long before_boxes, unsigned long before_lines) {
    if (!graphics_metrics) return;
    int zombies = 0, bullets = 0;
    for (int i = 0; i < MAX_ZOMBIES; ++i) if (zombie_alive[i]) ++zombies;
    for (int i = 0; i < MAX_BULLETS; ++i) if (bullet_alive[i]) ++bullets;
    double end = graphics_monotonic_ms();
    fprintf(graphics_metrics, "%lu,%.3f,%.3f,%lu,%lu,%d,%d\n",
        ++graphics_frame_index, end - graphics_metrics_start_ms, end - start,
        graphics_box_calls - before_boxes, graphics_line_calls - before_lines, zombies, bullets);
    if (!(graphics_frame_index % 60)) fflush(graphics_metrics);
}


#include <stdint.h>
#include <sys/mman.h>
#include <sys/ioctl.h>
#include <linux/fb.h>

static struct fb_var_screeninfo vi;
static struct fb_fix_screeninfo fi;
static unsigned char *fb;
#include "fpga_scanout.h"
#include "fpga_batch.h"

static uint8_t canvas[240][320];
static uint32_t palette[256];
static struct fpga_batch_client batch;
static int use_batch, render_only;
static volatile uint32_t *rect_regs;
static volatile uint32_t *scanout;
static int rect_failed;
static int scale, offset_x, offset_y;

static uint32_t channel(unsigned int v, struct fb_bitfield f)
{
    if (!f.length) return 0;
    return (uint32_t)(((uint64_t)v *
        ((1ULL << f.length) - 1) / 255) << f.offset);
}

static uint32_t convert_color(int c)
{
    unsigned int r = ((c >> 5) & 7) * 255 / 7;
    unsigned int g = ((c >> 2) & 7) * 255 / 7;
    unsigned int b = (c & 3) * 255 / 3;

    return channel(r, vi.red) |
           channel(g, vi.green) |
           channel(b, vi.blue) |
           channel(255, vi.transp);
}

static int fb_init(void)
{
    fd = open("/dev/fb0", O_RDWR);
    if (fd < 0) {
        perror("Opening framebuffer");
        return -1;
    }

    if (ioctl(fd, FBIOGET_VSCREENINFO, &vi) < 0 ||
        ioctl(fd, FBIOGET_FSCREENINFO, &fi) < 0) {
        perror("Framebuffer information");
        close(fd);
        return -1;
    }

    if (vi.bits_per_pixel != 32 ||
        vi.xres < 320 || vi.yres < 240 ||
        vi.red.length > 8 || vi.green.length > 8 ||
        vi.blue.length > 8 || vi.transp.length > 8 ||
        vi.xoffset + vi.xres > vi.xres_virtual ||
        vi.yoffset + vi.yres > vi.yres_virtual ||
        (uint64_t)(vi.xoffset + vi.xres) * 4 > fi.line_length ||
        (uint64_t)(vi.yoffset + vi.yres) *
        fi.line_length > fi.smem_len) {
        fprintf(stderr, "Unsupported framebuffer format\n");
        close(fd);
        return -1;
    }

    fb = mmap(NULL, fi.smem_len, PROT_READ | PROT_WRITE,
              MAP_SHARED, fd, 0);

    if (fb == MAP_FAILED) {
        perror("Framebuffer mmap");
        close(fd);
        return -1;
    }

    scale = vi.xres / 320;
    if (vi.yres / 240 < (unsigned)scale)
        scale = vi.yres / 240;

    offset_x = (vi.xres - 320 * scale) / 2;
    offset_y = (vi.yres - 240 * scale) / 2;

    for (int color = 0; color < 256; ++color) palette[color] = convert_color(color);

    screen_x = 320;
    screen_y = 240;

    fprintf(stderr, "Framebuffer: %ux%u, %u bpp, stride=%u\n",
           vi.xres, vi.yres, vi.bits_per_pixel,
           fi.line_length);

    return 0;
}

static void fb_box(int x1, int y1, int x2, int y2, int c)
{
    int y;

    if (x1 < 0) x1 = 0;
    if (y1 < 0) y1 = 0;
    if (x2 > 319) x2 = 319;
    if (y2 > 239) y2 = 239;

    if (x1 > x2 || y1 > y2) return;
    if (use_batch) {
        if (!rect_failed && batch_push(&batch, x1, y1, x2, y2, c)) {
            fprintf(stderr, "FPGA batch command capacity exceeded\n");
            rect_failed = 1;
            stop = 1;
        }
        return;
    }
    if (rect_regs) {
        if (!rect_failed &&
            rect_draw(rect_regs, offset_x + x1 * scale, offset_y + y1 * scale,
                      (x2 - x1 + 1) * scale, (y2 - y1 + 1) * scale, palette[c])) {
            fprintf(stderr, "FPGA rectangle did not complete correctly\n");
            rect_failed = 1;
            stop = 1;
        }
        return;
    }

    for (y = y1; y <= y2; y++)
        memset(&canvas[y][x1], c, x2 - x1 + 1);
}

static void fb_line(int x0, int y0, int x1, int y1, int c)
{
    if (x0 == x1 || y0 == y1) {
        fb_box(x0 < x1 ? x0 : x1, y0 < y1 ? y0 : y1,
               x0 > x1 ? x0 : x1, y0 > y1 ? y0 : y1, c);
        return;
    }
    int dx = abs(x1-x0), sx = x0<x1 ? 1 : -1;
    int dy = -abs(y1-y0), sy = y0<y1 ? 1 : -1;
    int err = dx+dy;

    while (1) {
        fb_box(x0,y0,x0,y0,c);
        if (x0 == x1 && y0 == y1) break;

        int e = 2*err;
        if (e >= dy) { err += dy; x0 += sx; }
        if (e <= dx) { err += dx; y0 += sy; }
    }
}

static void fb_sync(void)
{
    int x, y, sx, sy;

    if (use_batch) {
        if (!rect_failed && batch_submit(&batch, !render_only)) {
            fprintf(stderr, "FPGA batch failed or completion IRQ timed out\n");
            rect_failed = 1;
            stop = 1;
        }
        return;
    }
    if (render_only) return;
    if (rect_regs) {
        if (!rect_failed) {
            __sync_synchronize();
            memcpy(fb + RECT_FRAME_BYTES, fb, RECT_FRAME_BYTES);
            __sync_synchronize();
        }
        return;
    }

    for (y = 0; y < 240; y++) {
        uint32_t row[320 * scale];

        if (scale == 3) {
            for (x = 0; x < 320; ++x) {
                uint32_t pixel = palette[canvas[y][x]];
                row[3*x] = pixel;
                row[3*x+1] = pixel;
                row[3*x+2] = pixel;
            }
        } else {
            for (x = 0; x < 320; ++x)
                for (sx = 0; sx < scale; ++sx)
                    row[x*scale+sx] = palette[canvas[y][x]];
        }

        for (sy = 0; sy < scale; sy++) {
            unsigned char *dst = fb +
                (vi.yoffset + offset_y + y*scale+sy)
                * fi.line_length +
                (vi.xoffset + offset_x)*4;

            memcpy(dst, row, 320*scale*4);
        }
    }
}

long getTime(void)
{
    struct timeval t;
    gettimeofday(&t, NULL);
    return t.tv_sec * 1000L + t.tv_usec / 1000;
}

void stopGame(int signal_number)
{
    (void)signal_number;
    stop = 1;
}

void restoreKeyboard(void)
{
    if (terminal_changed) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old_terminal);
        terminal_changed = 0;
    }
}

int setupKeyboard(void)
{
    struct termios t;
    if (tcgetattr(STDIN_FILENO, &old_terminal) != 0) return -1;
    t = old_terminal;
    t.c_lflag &= ~(ICANON | ECHO);
    t.c_cc[VMIN] = 0;
    t.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &t) != 0) return -1;
    terminal_changed = 1;
    return 0;
}

void box(int x1, int y1, int x2, int y2, int color)
{
    fb_box(x1, y1, x2, y2, color);
    if (graphics_metrics) ++graphics_box_calls;
}

void line(int x1, int y1, int x2, int y2, int color)
{
    fb_line(x1, y1, x2, y2, color);
    if (graphics_metrics) ++graphics_line_calls;
}

enum Theme { HALLOWEEN, CHRISTMAS, SPACE, DR_WU, THEME_COUNT };

static const struct ThemeStyle {
    const char *key, *name, *loadout;
    int accent, panel;
} themes[THEME_COUNT] = {
    [HALLOWEEN] = {"halloween", "HALLOWEEN", "PUMPKINS", 0xF0, 0x41},
    [CHRISTMAS] = {"christmas", "CHRISTMAS", "PRESENTS", 0xBE, 0x08},
    [SPACE] = {"space", "SPACE", "LASERS", 0x1F, 0x02},
    [DR_WU] = {"dr-wu", "DR. WU", "FPGA BOARDS", 0xFC, 0x05},
};

static enum Theme theme;
static const char *speech;
static long speech_until;

static void drawGift(int x, int y)
{
    box(x-4,y-3,x+4,y+4,0xE0);
    box(x-5,y-4,x+5,y-2,0xE4);
    box(x-1,y-4,x+1,y+4,0xFC);
    box(x-3,y-6,x-1,y-5,0xFC);
    box(x+1,y-6,x+3,y-5,0xFC);
}

static void drawBoard(int x, int y)
{
    box(x-5,y-4,x+5,y+4,0x0C);
    box(x-4,y-3,x+4,y+2,0x18);
    box(x-2,y-2,x+1,y+1,0x00);
    box(x+3,y-2,x+5,y+1,0xB6);
    box(x-4,y+3,x+3,y+4,0xF8);
    box(x-4,y-3,x-3,y-2,0xBE);
}

static void drawPumpkin(int x, int y)
{
    box(x-3,y-3,x+3,y+3,0xF0);
    box(x-4,y-2,x+4,y+2,0xE8);
    box(x,y-5,x+1,y-4,0x18);
    box(x-2,y-1,x-1,y,0xFC);
    box(x+1,y-1,x+2,y,0xFC);
    box(x-1,y+2,x+1,y+2,0x40);
}

static void drawWu(int x, int y, int direction)
{
    box(x-7,y+12,x-2,y+18,0);
    box(x+2,y+12,x+7,y+18,0);
    /* Olive blazer and slate shirt from the classroom reference. */
    box(x-11,y-1,x+11,y+13,0x6D);
    box(x-8,y-3,x+8,y+12,0x91);
    box(x-4,y-3,x+4,y+12,0x4A);
    box(x-1,y-2,x+1,y+9,0x29);
    box(x-7,y-2,x-5,y+3,0xB6);
    box(x+5,y-2,x+7,y+3,0xB6);
    box(x-7,y+8,x-5,y+8,0x6D);
    box(x,y+4,x,y+4,0x92);
    box(x-7,y-18,x+7,y-4,0xF2);
    box(x-8,y-14,x+8,y-8,0xD1);
    box(x-6,y-16,x+6,y-5,0xF2);
    box(x-7,y-19,x+6,y-16,0);
    box(x-5,y-21,x+4,y-19,0);
    box(x-2,y-22,x+2,y-21,0);
    box(x-4,y-20,x+3,y-20,0x24);
    box(x-8,y-18,x-7,y-13,0);
    box(x+6,y-18,x+7,y-13,0);
    box(x-7,y-13,x+7,y-12,0x49);
    box(x-6,y-12,x-2,y-9,0x01);
    box(x+2,y-12,x+6,y-9,0x01);
    box(x-5,y-11,x-3,y-10,0xDA);
    box(x+3,y-11,x+5,y-10,0xDA);
    box(x-2,y-6,x+2,y-6,0xA4);
    int hand = x + (direction < 0 ? -12 : 12);
    box(hand-5,y+5,hand+5,y+13,0xA4);
    drawBoard(hand,y+4);
}

static void drawLab(void)
{
    box(0,0,319,239,0x26);
    box(0,18,319,76,0x49);
    box(62,25,256,63,0x01);
    box(67,30,251,58,0x09);
    for (int x=17; x<319; x+=72) {
        box(x,83,x+49,91,0x92);
        box(x+4,92,x+7,108,0x48);
        box(x+42,92,x+45,108,0x48);
        drawBoard(x+24,78);
    }
    for (int y=113; y<240; y+=25) {
        box(0,y,319,y,0x49);
        for (int x=9; x<320; x+=38) box(x,y+8,x+1,y+9,0x4E);
    }
}
void drawBackground(void)
{
    int row, col, sx, sy, x1, x2, y2, color;
    if (theme == DR_WU) { drawLab(); return; }
    if (theme == CHRISTMAS) {
        box(0,0,319,239,0xDB);
        for (row=24; row<240; row+=15)
            for (col=4; col<320; col+=21) {
                int x=(col+row*3)%320;
                box(x,row,x+1,row+1,0xFF);
            }
        for (col=14; col<320; col+=72) {
            box(col-2,24,col+2,35,0x64);
            box(col-9,22,col+9,29,0x10);
            box(col-6,16,col+6,24,0x14);
            box(col-3,11,col+3,18,0x18);
        }
        return;
    }
    if (theme == SPACE) {
        box(0,0,319,239,0x01);
        for (row=23; row<240; row+=13)
            for (col=3; col<320; col+=29) {
                int x=(col+row*7)%320;
                box(x,row,x+1,row+1,0xB7);
            }
        for (col=0; col<320; col+=40)
            line(col,20,col,239,0x05);
        for (row=20; row<240; row+=40)
            line(0,row,319,row,0x05);
        return;
    }
    box(0, 0, screen_x - 1, screen_y - 1, 0x49);
    for (row = 0; row < screen_y / 9 + 1; row++) {
        for (col = -1; col < screen_x / 16 + 2; col++) {
            sx = col * 16 + (row % 2) * 8;
            sy = row * 9;
            if ((row + col + 300) % 4 == 0) color = 0xB6;
            else if ((row + col + 300) % 4 == 1) color = 0x92;
            else color = 0x49;
            x1 = sx;
            x2 = sx + 14;
            y2 = sy + 7;
            if (x1 < 0) x1 = 0;
            if (x2 >= screen_x) x2 = screen_x - 1;
            if (y2 >= screen_y) y2 = screen_y - 1;
            if (x1 <= x2 && sy <= y2) box(x1, sy, x2, y2, color);
        }
    }
}

void drawGun(int x, int y, int dx, int dy)
{
    int hx, hy;
    if (dx == 1 && dy == 0) {
        box(x + 11, y + 6, x + 14, y + 9, 0xF1);
        box(x + 14, y + 6, x + 16, y + 11, 0x00);
        box(x + 15, y + 4, x + 20, y + 7, 0x00);
        box(x + 20, y + 4, x + 26, y + 6, 0x00);
        line(x + 17, y + 4, x + 24, y + 4, 0x92);
        box(x + 25, y + 3, x + 26, y + 4, 0x00);
    } else if (dx == -1 && dy == 0) {
        box(x - 14, y + 6, x - 11, y + 9, 0xF1);
        box(x - 16, y + 6, x - 14, y + 11, 0x00);
        box(x - 20, y + 4, x - 15, y + 7, 0x00);
        box(x - 26, y + 4, x - 20, y + 6, 0x00);
        line(x - 24, y + 4, x - 17, y + 4, 0x92);
        box(x - 26, y + 3, x - 25, y + 4, 0x00);
    } else if (dx == 0 && dy == -1) {
        box(x + 10, y + 5, x + 13, y + 6, 0x00);
        box(x + 11, y + 1, x + 14, y + 4, 0x00);
        box(x + 12, y - 7, x + 13, y + 1, 0x00);
        box(x + 13, y - 8, x + 14, y - 7, 0x00);
        box(x + 9, y + 4, x + 11, y + 7, 0xF1);
    } else if (dx == 0 && dy == 1) {
        box(x - 13, y + 5, x - 10, y + 6, 0x00);
        box(x - 14, y + 7, x - 11, y + 10, 0x00);
        box(x - 13, y + 10, x - 12, y + 18, 0x00);
        box(x - 14, y + 18, x - 13, y + 19, 0x00);
        box(x - 10, y + 4, x - 8, y + 7, 0xF1);
    } else if (dx == 1 && dy == -1) {
        hx = x + 11; hy = y + 7;
        box(hx - 2, hy + 1, hx, hy + 3, 0xF1);
        box(hx, hy - 1, hx + 3, hy + 2, 0x00);
        box(hx + 1, hy + 1, hx + 3, hy + 6, 0x00);
        box(hx + 3, hy - 3, hx + 5, hy - 1, 0x00);
        box(hx + 5, hy - 5, hx + 7, hy - 3, 0x00);
        box(hx + 7, hy - 7, hx + 9, hy - 5, 0x00);
        box(hx + 9, hy - 9, hx + 11, hy - 7, 0x00);
    } else if (dx == -1 && dy == -1) {
        hx = x - 11; hy = y + 7;
        box(hx, hy + 1, hx + 2, hy + 3, 0xF1);
        box(hx - 3, hy - 1, hx, hy + 2, 0x00);
        box(hx - 3, hy + 1, hx - 1, hy + 6, 0x00);
        box(hx - 5, hy - 3, hx - 3, hy - 1, 0x00);
        box(hx - 7, hy - 5, hx - 5, hy - 3, 0x00);
        box(hx - 9, hy - 7, hx - 7, hy - 5, 0x00);
        box(hx - 11, hy - 9, hx - 9, hy - 7, 0x00);
    } else if (dx == 1 && dy == 1) {
        hx = x + 11; hy = y + 7;
        box(hx - 2, hy - 1, hx, hy + 1, 0xF1);
        box(hx, hy - 1, hx + 3, hy + 2, 0x00);
        box(hx + 1, hy + 1, hx + 3, hy + 6, 0x00);
        box(hx + 3, hy + 2, hx + 5, hy + 4, 0x00);
        box(hx + 5, hy + 4, hx + 7, hy + 6, 0x00);
        box(hx + 7, hy + 6, hx + 9, hy + 8, 0x00);
        box(hx + 9, hy + 8, hx + 11, hy + 10, 0x00);
    } else if (dx == -1 && dy == 1) {
        hx = x - 11; hy = y + 7;
        box(hx, hy - 1, hx + 2, hy + 1, 0xF1);
        box(hx - 3, hy - 1, hx, hy + 2, 0x00);
        box(hx - 3, hy + 1, hx - 1, hy + 6, 0x00);
        box(hx - 5, hy + 2, hx - 3, hy + 4, 0x00);
        box(hx - 7, hy + 4, hx - 5, hy + 6, 0x00);
        box(hx - 9, hy + 6, hx - 7, hy + 8, 0x00);
        box(hx - 11, hy + 8, hx - 9, hy + 10, 0x00);
    }
}

void drawPlayer(int x, int y, int dx, int dy)
{
    if (theme == DR_WU) { drawWu(x,y,dx); return; }
    if (theme != HALLOWEEN) {
        box(x-7,y+12,x-2,y+18,0x00);
        box(x+2,y+12,x+7,y+18,0x00);
        box(x-11,y,x+11,y+10,theme==CHRISTMAS?0xE0:0x92);
        box(x-8,y-2,x+8,y+13,theme==CHRISTMAS?0xE0:0xFF);
        box(x-7,y+8,x+7,y+10,0x00);
        box(x-2,y+8,x+2,y+10,0xFC);
        box(x-7,y-16,x+7,y-3,theme==CHRISTMAS?0xF1:0xB6);
        if (theme==CHRISTMAS) {
            box(x-8,y-17,x+8,y-14,0xFF);
            box(x-6,y-22,x+5,y-17,0xE0);
            box(x+5,y-23,x+8,y-20,0xFF);
            box(x-6,y-7,x+6,y-3,0xFF);
            box(x-4,y-12,x-3,y-10,0);
            box(x+3,y-12,x+4,y-10,0);
        } else {
            box(x-6,y-13,x+6,y-6,0x03);
            line(x-4,y-12,x+3,y-12,0x1F);
            box(x-11,y+2,x-8,y+9,0x1F);
        }
        if (theme == CHRISTMAS) {
            int hand = x + (dx < 0 ? -13 : 13);
            box(hand-5,y+3,hand+5,y+13,0x88);
            drawGift(hand,y+4);
        } else {
            drawGun(x,y,dx,dy);
        }
        return;
    }
    box(x - 7, y + 14, x - 2, y + 18, 0x00);
    box(x + 2, y + 14, x + 7, y + 18, 0x00);
    box(x - 6, y + 9, x - 2, y + 15, 0x01);
    box(x + 2, y + 9, x + 6, y + 15, 0x01);
    box(x - 11, y, x - 8, y + 5, 0x02);
    box(x - 11, y + 5, x - 8, y + 9, 0xF1);
    box(x + 8, y, x + 11, y + 5, 0x02);
    box(x + 8, y + 5, x + 11, y + 9, 0xF1);
    box(x - 8, y - 1, x + 8, y + 12, 0x01);
    box(x - 7, y, x + 7, y + 11, 0x03);
    line(x - 6, y + 2, x - 6, y + 9, 0x02);
    line(x + 6, y + 2, x + 6, y + 9, 0x02);
    box(x - 6, y + 11, x + 6, y + 12, 0x00);
    box(x - 1, y + 11, x + 1, y + 12, 0xB6);
    box(x - 2, y - 5, x + 2, y, 0xF1);
    box(x - 4, y - 1, x - 2, y, 0xFF);
    box(x + 2, y - 1, x + 4, y, 0xFF);
    box(x - 6, y - 15, x + 6, y - 5, 0xF1);
    box(x - 7, y - 11, x - 6, y - 8, 0xF1);
    box(x + 6, y - 11, x + 7, y - 8, 0xF1);
    box(x - 6, y - 17, x + 6, y - 15, 0x00);
    box(x - 6, y - 15, x - 5, y - 12, 0x00);
    box(x + 5, y - 15, x + 6, y - 13, 0x00);
    line(x - 4, y - 13, x - 2, y - 13, 0x00);
    line(x + 2, y - 13, x + 4, y - 13, 0x00);
    box(x - 4, y - 11, x - 3, y - 10, 0x00);
    box(x + 3, y - 11, x + 4, y - 10, 0x00);
    box(x, y - 9, x, y - 8, 0xD1);
    line(x - 2, y - 6, x + 2, y - 6, 0x00);
    drawPumpkin(x + (dx < 0 ? -13 : 13), y + 6);
    if (dx == 0 && dy == 1) box(x - 8, y + 7, x - 8, y + 9, 0xF1);
}

void drawZombie(int x, int y)
{
    if (theme == DR_WU) {
        box(x-7,y+6,x-3,y+16,0x49);
        box(x+3,y+6,x+7,y+16,0x49);
        box(x-10,y-11,x+10,y+8,0x92);
        box(x-8,y-9,x+8,y,0x01);
        box(x-5,y-6,x-3,y-4,0xE4);
        box(x+3,y-6,x+5,y-4,0xE4);
        box(x-3,y+3,x+3,y+5,0x1C);
        box(x,y-16,x,y-11,0xB6);
        box(x-1,y-17,x+1,y-16,0xFC);
        return;
    }
    if (theme == CHRISTMAS) {
        box(x-10,y+3,x+10,y+17,0xFF);
        box(x-12,y+6,x+12,y+14,0xFF);
        box(x-7,y-14,x+7,y+2,0xFF);
        box(x-9,y-18,x+9,y-15,0x00);
        box(x-5,y-22,x+5,y-18,0x00);
        box(x-4,y-10,x-3,y-8,0);
        box(x+3,y-10,x+4,y-8,0);
        box(x,y-6,x+5,y-4,0xF0);
        box(x-8,y,x+8,y+3,0xE0);
        box(x,y+6,x+1,y+7,0);
        box(x,y+11,x+1,y+12,0);
        return;
    }
    if (theme == SPACE) {
        box(x-8,y+8,x-2,y+17,0xA3);
        box(x+2,y+8,x+8,y+17,0xA3);
        box(x-10,y-1,x+10,y+11,0xA3);
        box(x-12,y-14,x+12,y-3,0x1C);
        box(x-8,y-18,x+8,y-15,0x1C);
        box(x-8,y-12,x-3,y-7,0);
        box(x+3,y-12,x+8,y-7,0);
        box(x-6,y-11,x-5,y-10,0xFF);
        box(x+5,y-11,x+6,y-10,0xFF);
        box(x-3,y-5,x+3,y-4,0);
        return;
    }
    box(x - 7, y + 14, x - 2, y + 18, 0x20);
    box(x + 2, y + 14, x + 7, y + 18, 0x20);
    box(x - 7, y + 9, x - 1, y + 15, 0x48);
    box(x + 1, y + 9, x + 7, y + 15, 0x48);
    box(x - 5, y + 11, x - 3, y + 13, 0x92);
    box(x + 4, y + 12, x + 6, y + 14, 0x64);
    box(x - 12, y + 1, x - 9, y + 9, 0x4C);
    box(x + 9, y + 1, x + 12, y + 9, 0x4C);
    box(x - 12, y + 6, x - 9, y + 9, 0x6C);
    box(x + 9, y + 6, x + 12, y + 9, 0x6C);
    box(x - 9, y - 1, x + 9, y + 10, 0x20);
    box(x - 8, y, x + 8, y + 9, 0xB6);
    box(x - 7, y + 8, x - 5, y + 11, 0xB6);
    box(x - 2, y + 8, x + 1, y + 10, 0xB6);
    box(x + 5, y + 8, x + 7, y + 11, 0xB6);
    box(x - 7, y + 2, x - 5, y + 3, 0x6C);
    box(x + 4, y + 3, x + 6, y + 5, 0x6C);
    box(x, y + 5, x + 1, y + 7, 0x5A);
    box(x - 3, y - 5, x + 3, y, 0x4C);
    box(x - 7, y - 16, x + 7, y - 5, 0x4C);
    box(x - 8, y - 12, x - 7, y - 9, 0x6C);
    box(x + 7, y - 12, x + 8, y - 9, 0x6C);
    box(x - 5, y - 9, x + 5, y - 7, 0x6C);
    box(x - 7, y - 18, x + 5, y - 16, 0x20);
    box(x - 8, y - 16, x - 5, y - 14, 0x20);
    box(x + 4, y - 16, x + 7, y - 13, 0x20);
    box(x - 4, y - 19, x - 3, y - 17, 0x20);
    box(x + 1, y - 19, x + 2, y - 17, 0x20);
    box(x + 4, y - 17, x + 5, y - 15, 0x6C);
    box(x - 5, y - 13, x - 3, y - 11, 0x00);
    box(x + 3, y - 13, x + 5, y - 11, 0x00);
    box(x - 1, y - 10, x, y - 9, 0x44);
    box(x - 3, y - 7, x + 4, y - 5, 0x20);
    box(x - 2, y - 7, x - 1, y - 6, 0xFF);
    box(x + 2, y - 7, x + 3, y - 6, 0xFF);
    box(x + 4, y - 5, x + 4, y - 3, 0x6C);
}

/* Each glyph row packs five pixels. Draw adjacent pixels in one rectangle. */
static const unsigned char glyphs['Z' - ' ' + 1][7] = {
    ['!' - ' '] = {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04},
    ['.' - ' '] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06},
    ['/' - ' '] = {0x01, 0x01, 0x02, 0x04, 0x08, 0x10, 0x10},
    ['0' - ' '] = {0x0e, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0e},
    ['1' - ' '] = {0x04, 0x0c, 0x04, 0x04, 0x04, 0x04, 0x0e},
    ['2' - ' '] = {0x0e, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1f},
    ['3' - ' '] = {0x1e, 0x01, 0x01, 0x0e, 0x01, 0x01, 0x1e},
    ['4' - ' '] = {0x02, 0x06, 0x0a, 0x12, 0x1f, 0x02, 0x02},
    ['5' - ' '] = {0x1f, 0x10, 0x10, 0x1e, 0x01, 0x01, 0x1e},
    ['6' - ' '] = {0x0e, 0x10, 0x10, 0x1e, 0x11, 0x11, 0x0e},
    ['7' - ' '] = {0x1f, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08},
    ['8' - ' '] = {0x0e, 0x11, 0x11, 0x0e, 0x11, 0x11, 0x0e},
    ['9' - ' '] = {0x0e, 0x11, 0x11, 0x0f, 0x01, 0x01, 0x0e},
    ['=' - ' '] = {0x00, 0x00, 0x1f, 0x00, 0x1f, 0x00, 0x00},
    ['?' - ' '] = {0x0e, 0x11, 0x01, 0x06, 0x04, 0x00, 0x04},
    ['A' - ' '] = {0x0e, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
    ['B' - ' '] = {0x1e, 0x11, 0x11, 0x1e, 0x11, 0x11, 0x1e},
    ['C' - ' '] = {0x0f, 0x10, 0x10, 0x10, 0x10, 0x10, 0x0f},
    ['D' - ' '] = {0x1e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1e},
    ['E' - ' '] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x1f},
    ['F' - ' '] = {0x1f, 0x10, 0x10, 0x1e, 0x10, 0x10, 0x10},
    ['G' - ' '] = {0x0f, 0x10, 0x10, 0x17, 0x11, 0x11, 0x0e},
    ['H' - ' '] = {0x11, 0x11, 0x11, 0x1f, 0x11, 0x11, 0x11},
    ['I' - ' '] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1f},
    ['J' - ' '] = {0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0c},
    ['K' - ' '] = {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11},
    ['L' - ' '] = {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1f},
    ['M' - ' '] = {0x11, 0x1b, 0x15, 0x15, 0x11, 0x11, 0x11},
    ['N' - ' '] = {0x11, 0x19, 0x15, 0x15, 0x13, 0x11, 0x11},
    ['O' - ' '] = {0x0e, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
    ['P' - ' '] = {0x1e, 0x11, 0x11, 0x1e, 0x10, 0x10, 0x10},
    ['Q' - ' '] = {0x0e, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0d},
    ['R' - ' '] = {0x1e, 0x11, 0x11, 0x1e, 0x14, 0x12, 0x11},
    ['S' - ' '] = {0x0f, 0x10, 0x10, 0x0e, 0x01, 0x01, 0x1e},
    ['T' - ' '] = {0x1f, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},
    ['U' - ' '] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0e},
    ['V' - ' '] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x0a, 0x04},
    ['W' - ' '] = {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0a},
    ['X' - ' '] = {0x11, 0x11, 0x0a, 0x04, 0x0a, 0x11, 0x11},
    ['Y' - ' '] = {0x11, 0x11, 0x0a, 0x04, 0x04, 0x04, 0x04},
    ['Z' - ' '] = {0x1f, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1f},
};

static void textStyled(int x, int y, const char *message, int size, int color)
{
    for (; *message; ++message, x += 6 * size) {
        unsigned char ch = (unsigned char)toupper((unsigned char)*message);
        if (ch < ' ' || ch > 'Z') continue;
        for (int row = 0; row < 7; ++row) {
            unsigned pixels = glyphs[ch - ' '][row];
            for (int start = 0, end; start < 5; start = end) {
                end = start + 1;
                if (!(pixels & (16u >> start))) continue;
                while (end < 5 && (pixels & (16u >> end))) ++end;
                box(x + start*size, y + row*size, x + end*size - 1,
                    y + (row+1)*size - 1, color);
            }
        }
    }
}

void drawText(int x, int y, const char *message)
{
    textStyled(x, y, message, 1, 0xFF);
}

static void centeredText(int y, const char *message, int size, int color)
{
    int width = ((int)strlen(message) * 6 - 1) * size;
    textStyled((320-width)/2,y,message,size,color);
}

void drawHearts(void)
{
    int i, xx, color;
    for (i = 0; i < 5; i++) {
        xx = screen_x - 55 + i * 10;
        color = (i < lives) ? 0xE0 : 0x49;
        box(xx + 1, 3, xx + 2, 4, color);
        box(xx + 5, 3, xx + 6, 4, color);
        box(xx, 5, xx + 7, 7, color);
        box(xx + 1, 8, xx + 6, 8, color);
        box(xx + 2, 9, xx + 5, 9, color);
        box(xx + 3, 10, xx + 4, 10, color);
    }
}

void drawAmmo(void)
{
    int i, start, color;
    char count[24];
    box(0, 0, screen_x - 1, 17, 0x00);
    drawText(5, 5, "KILLS");
    sprintf(count, "%d", kills);
    drawText(39, 5, count);
    centeredText(2, themes[theme].loadout, 1, 0xFF);
    start = (screen_x - 107) / 2;
    for (i = 0; i < MAGAZINE_SIZE; i++) {
        color = (i < ammo) ? themes[theme].accent : 0x49;
        box(start + i * 9, 11, start + i * 9 + 6, 15, color);
    }
    drawHearts();
    box(0,17,319,17,themes[theme].accent);
    if (reloading && ((getTime() - reload_start) / 250) % 2 == 0) {
        box(130, 1, 190, 9, 0x00);
        centeredText(2, "RELOADING", 1, 0xFF);
    }
}

void addBullet(int x, int y, int dx, int dy)
{
    int i;
    if (reloading || ammo == 0) return;
    for (i = 0; i < MAX_BULLETS; i++) if (!bullet_alive[i]) break;
    if (i == MAX_BULLETS) return;

    if (theme != SPACE) {
        bx[i] = x + dx * 15;
        by[i] = y + 5 + dy * 15;
    }
    else if (dx == 1 && dy == 0) { bx[i] = x + 28; by[i] = y + 5; }
    else if (dx == -1 && dy == 0) { bx[i] = x - 29; by[i] = y + 5; }
    else if (dx == 0 && dy == -1) { bx[i] = x + 13; by[i] = y - 11; }
    else if (dx == 0 && dy == 1) { bx[i] = x - 14; by[i] = y + 22; }
    else if (dx == 1 && dy == -1) { bx[i] = x + 24; by[i] = y - 5; }
    else if (dx == -1 && dy == -1) { bx[i] = x - 25; by[i] = y - 5; }
    else if (dx == 1 && dy == 1) { bx[i] = x + 24; by[i] = y + 20; }
    else { bx[i] = x - 25; by[i] = y + 20; }

    bdx[i] = dx; bdy[i] = dy; bullet_alive[i] = 1;
    ammo--;
    if (ammo == 0) { reloading = 1; reload_start = getTime(); }
}

void moveBullets(void)
{
    int i, j, step;
    for (i = 0; i < MAX_BULLETS; i++) {
        if (!bullet_alive[i]) continue;
        for (step = 0; step < BULLET_SPEED && bullet_alive[i]; step++) {
            bx[i] += bdx[i]; by[i] += bdy[i];
            if (bx[i] < 0 || bx[i] >= screen_x - 1 || by[i] < 18 || by[i] >= screen_y - 1) {
                bullet_alive[i] = 0;
                break;
            }
            for (j = 0; j < MAX_ZOMBIES; j++) {
                if (zombie_alive[j] &&
                    bx[i] + 1 >= zx[j] - 12 && bx[i] <= zx[j] + 12 &&
                    by[i] + 1 >= zy[j] - 19 && by[i] <= zy[j] + 18) {
                    zombie_alive[j] = 0; bullet_alive[i] = 0; kills++;
                    if (theme == DR_WU && kills % 3 == 0) {
                        speech = (kills / 3) % 2 ? "Any questions...?" :
                                 "No questions? Then question for you.";
                        speech_until = getTime() + 2200;
                    } else if (theme == CHRISTMAS && kills % 3 == 0) {
                        speech = (kills / 3) % 2 ? "Ho Ho Ho!" : "Merry Christmas!";
                        speech_until = getTime() + 1800;
                    }
                    printf("\rZombies eliminated: %d   ", kills);
                    fflush(stdout);
                    break;
                }
            }
        }
    }
}

int spawnDelay(long elapsed)
{
    if (elapsed < 15000) return 3000;
    if (elapsed < 30000) return 2000;
    if (elapsed < 45000) return 1000;
    return 500;
}

void spawnZombie(int px, int py)
{
    int i, side;
    for (i = 0; i < MAX_ZOMBIES; i++) if (!zombie_alive[i]) break;
    if (i == MAX_ZOMBIES) return;
    side = rand() % 4;
    if (side == 0) { zx[i] = 13; zy[i] = 45 + rand() % (screen_y - 70); }
    else if (side == 1) { zx[i] = screen_x - 14; zy[i] = 45 + rand() % (screen_y - 70); }
    else if (side == 2) { zx[i] = 13 + rand() % (screen_x - 26); zy[i] = 44; }
    else { zx[i] = 13 + rand() % (screen_x - 26); zy[i] = screen_y - 20; }
    if (abs(zx[i] - px) < 28 && abs(zy[i] - py) < 35) {
        if (side <= 1) zy[i] = (py < screen_y / 2) ? screen_y - 20 : 44;
        else zx[i] = (px < screen_x / 2) ? screen_x - 14 : 13;
    }
    zombie_alive[i] = 1;
}

void checkPlayerHit(int px, int py, long now)
{
    int i;
    if (now - last_hit < 1000) return;
    for (i = 0; i < MAX_ZOMBIES; i++) {
        if (zombie_alive[i] && abs(zx[i] - px) < 17 && abs(zy[i] - py) < 25) {
            lives--;
            last_hit = now;
            printf("\rLives: %d  Zombies eliminated: %d    ", lives, kills);
            fflush(stdout);
            return;
        }
    }
}

void moveZombies(int px, int py)
{
    int i;
    for (i = 0; i < MAX_ZOMBIES; i++) {
        if (!zombie_alive[i]) continue;
        if (zx[i] < px - 2) zx[i]++;
        else if (zx[i] > px + 2) zx[i]--;
        if (zy[i] < py - 2) zy[i]++;
        else if (zy[i] > py + 2) zy[i]--;
    }
}

void drawScreen(int x, int y, int dx, int dy)
{
    int i;
    double started = 0;
    unsigned long before_boxes = 0, before_lines = 0;
    if (graphics_metrics) {
        started = graphics_monotonic_ms();
        before_boxes = graphics_box_calls;
        before_lines = graphics_line_calls;
    }
    drawBackground();
    for (i = 0; i < MAX_ZOMBIES; i++)
        if (zombie_alive[i]) drawZombie(zx[i], zy[i]);
    if (getTime() - last_hit >= 1000 || (getTime() / 120) % 2 == 0)
        drawPlayer(x, y, dx, dy);
    for (i = 0; i < MAX_BULLETS; i++) {
        if (!bullet_alive[i]) continue;
        int px = bx[i], py = by[i];
        switch (theme) {
        case CHRISTMAS: drawGift(px,py); break;
        case DR_WU: drawBoard(px,py); break;
        case HALLOWEEN: drawPumpkin(px,py); break;
        case SPACE:
            box(px-3*bdx[i]-1,py-3*bdy[i]-1,px-3*bdx[i]+1,py-3*bdy[i]+1,0x07);
            box(px-1,py-1,px+1,py+1,0xBF);
            break;
        default: break;
        }
    }
    drawAmmo();
    if (speech && getTime() < speech_until) {
        int width = (int)strlen(speech) * 6 + 13;
        int left = (320-width)/2;
        box(left,24,left+width,39,themes[theme].accent);
        box(left+1,25,left+width-1,38,themes[theme].panel);
        centeredText(29,speech,1,0xFF);
    }
    fb_sync();
    graphics_metrics_frame(started, before_boxes, before_lines);
}

void drawGameOver(long seconds)
{
    char count[32];
    int left = (screen_x - 196) / 2;
    int top = (screen_y - 114) / 2;
    drawBackground();
    box(left, top, left + 195, top + 113, 0x00);
    line(left, top, left + 195, top, 0xE0);
    line(left, top + 113, left + 195, top + 113, 0xE0);
    line(left, top, left, top + 113, 0xE0);
    line(left + 195, top, left + 195, top + 113, 0xE0);
    drawText((screen_x - 9 * 6) / 2, top + 14, "GAME OVER");
    sprintf(count, "KILLS %d", kills);
    drawText((screen_x - (int)strlen(count) * 6) / 2, top + 43, count);
    sprintf(count, "TIME %ld S", seconds);
    drawText((screen_x - (int)strlen(count) * 6) / 2, top + 58, count);
    drawText((screen_x - 7 * 6) / 2, top + 82, "R RETRY");
    drawText((screen_x - 6 * 6) / 2, top + 96, "X EXIT");
    fb_sync();
}

void resetGame(int *x, int *y)
{
    int i;
    for (i = 0; i < MAX_BULLETS; i++) bullet_alive[i] = 0;
    for (i = 0; i < MAX_ZOMBIES; i++) zombie_alive[i] = 0;
    ammo = MAGAZINE_SIZE;
    reloading = 0;
    reload_start = 0;
    kills = 0;
    speech = NULL;
    lives = 5;
    game_start = getTime();
    last_hit = game_start - 1000;
    *x = screen_x / 2;
    *y = screen_y / 2;
    spawnZombie(*x, *y);
    spawnZombie(*x, *y);
    spawnZombie(*x, *y);
}

enum { KEY_LEFT = 256, KEY_RIGHT, KEY_ESCAPE };

static int readGameKey(void)
{
    enum { NORMAL, ESCAPED, SEQUENCE };
    static int state;
    static double deadline;
    unsigned char ch;

    while (read(STDIN_FILENO, &ch, 1) == 1) {
        if (ch == 27) {
            state = ESCAPED;
            deadline = graphics_monotonic_ms() + 100;
            continue;
        }
        if (state == ESCAPED && (ch == '[' || ch == 'O')) {
            state = SEQUENCE;
            continue;
        }
        if (state == SEQUENCE) {
            if (ch < 0x40) continue;
            state = NORMAL;
            if (ch == 'D') return KEY_LEFT;
            if (ch == 'C') return KEY_RIGHT;
            continue;
        }
        if (state == ESCAPED) {
            state = NORMAL;
            return KEY_ESCAPE;
        }
        return tolower(ch);
    }
    if (state != NORMAL && graphics_monotonic_ms() >= deadline) {
        int key = state == ESCAPED ? KEY_ESCAPE : 0;
        state = NORMAL;
        return key;
    }
    return 0;
}

static void disc(int cx, int cy, int radius, int color)
{
    int span = 0;
    for (int y = radius; y >= 0; --y) {
        int next = span + 1;
        while (next*next + y*y <= radius*radius) {
            span = next;
            ++next;
        }
        box(cx-span,cy-y,cx+span,cy-y,color);
        if (y) box(cx-span,cy+y,cx+span,cy+y,color);
    }
}

static void menuBackdrop(void)
{
    const struct ThemeStyle *style = &themes[theme];
    box(0,0,319,239,style->panel);
    if (theme == DR_WU) {
        drawLab();
        box(0,0,319,67,0x01);
        for (int x = 12; x < 320; x += 25) {
            box(x,69,x+12,70,0xFC);
            box(x+12,70,x+13,84,0x92);
            box(x+11,83,x+14,86,0xFC);
        }
        return;
    }
    for (int i = 0; i < 49; ++i) {
        int x = (i*73+21)%320, y = 14+(i*37)%150;
        int color = i % 7 == 0 ? style->accent : theme == HALLOWEEN ? 0x66 : 0xB6;
        box(x,y,x+(i%9 == 0),y+(i%9 == 0),color);
    }
    if (theme == HALLOWEEN) {
        disc(267,86,24,0xE8);
        disc(277,77,21,0x41);
        for (int x=15; x<308; x+=29) {
            box(x-3,143-(x%13),x+5,158,0x20);
            box(x,140-(x%13),x+2,149,0x20);
        }
        drawPumpkin(36,148);
        drawPumpkin(276,152);
    } else if (theme == CHRISTMAS) {
        box(0,147,319,166,0xDB);
        for (int x=39; x<310; x+=59) {
            for (int y=0; y<21; ++y)
                box(x-y/2,117+y,x+y/2,117+y,0x14);
            box(x-2,138,x+2,148,0x88);
            box(x-1,115,x+1,118,0xFC);
        }
        drawGift(45,150);
        drawGift(266,151);
    } else {
        disc(270,105,23,0x0B);
        disc(265,101,20,0x13);
        box(238,111,298,113,0x8E);
        box(248,116,285,116,0x0F);
    }
}

static void drawMenu(void)
{
    const struct ThemeStyle *style = &themes[theme];
    menuBackdrop();
    box(0,0,319,57,0x00);
    box(0,57,319,58,style->accent);
    centeredText(13,"HOLIDAY SURVIVAL",2,0xFF);
    centeredText(39,"SELECT A THEME",1,style->accent);

    box(125,70,194,131,0x00);
    box(132,125,187,126,style->accent);
    drawPlayer(160,102,1,0);
    box(73,135,246,165,0x00);
    centeredText(143,style->name,2,style->accent);
    box(80,147,84,149,style->accent);
    box(235,147,239,149,style->accent);

    box(0,170,319,239,0x00);
    for (int i = 0; i < THEME_COUNT; ++i) {
        int x = 13 + 74*i;
        int active = i == (int)theme;
        box(x,174,x+70,191,active ? style->accent : 0x49);
        if (!active) box(x+1,175,x+69,190,0x00);
        int label = (int)strlen(themes[i].name)*6-1;
        textStyled(x+(71-label)/2,179,themes[i].name,1,active ? 0x00 : 0xDB);
    }
    centeredText(201,"LEFT / RIGHT = CHANGE THEME",1,0xDB);
    centeredText(215,"ENTER = START    X / ESC = EXIT",1,0xFF);
    fb_sync();
}

static void selectTheme(void)
{
    drawMenu();
    while (!stop) {
        int key = readGameKey();
        switch (key) {
        case KEY_LEFT:
            theme = (theme + THEME_COUNT - 1) % THEME_COUNT;
            drawMenu();
            break;
        case KEY_RIGHT:
            theme = (theme + 1) % THEME_COUNT;
            drawMenu();
            break;
        case '\r': case '\n':
            return;
        case KEY_ESCAPE: case 'x':
            stop = 1;
            break;
        default:
            usleep(10000);
            break;
        }
    }
}

int main(int argc, char **argv)
{
    int key, x, y, dx, dy, aim_x, aim_y, redraw, retry;
    long last_move, last_frame, last_spawn, now, seconds;

    if (argc > 1) {
        int selected;
        for (selected = 0; selected < THEME_COUNT; ++selected)
            if (!strcmp(argv[1], themes[selected].key)) break;
        if (selected == THEME_COUNT || argc != 2) {
            fprintf(stderr,"Usage: %s [halloween|christmas|space|dr-wu]\n",argv[0]);
            return 1;
        }
        theme = selected;
    }
    if (fb_init() != 0) return 1;
    const char *render = getenv("ENEB454_RENDERER");
    if (render && strcmp(render, "cpu") && strcmp(render, "fpga") && strcmp(render, "fpga-batch")) {
        fprintf(stderr, "Set ENEB454_RENDERER to cpu, fpga, or fpga-batch\n");
        munmap(fb, fi.smem_len);
        close(fd);
        return 1;
    }
    if (render && !strcmp(render, "fpga")) {
        if (rect_layout_valid(&fi, &vi) && fi.smem_len >= 2 * RECT_FRAME_BYTES)
            rect_regs = rect_open();
        if (!rect_regs) {
            fprintf(stderr, "FPGA renderer unavailable. Use the CPU backend.\n");
            munmap(fb, fi.smem_len);
            close(fd);
            return 1;
        }
    }
    if (render && !strcmp(render, "fpga-batch")) {
        if (!batch_framebuffer_valid(&fi, &vi) || batch_open(&batch)) {
            fprintf(stderr, "Batch renderer unavailable. Check the candidate image and IRQ driver.\n");
            munmap(fb, fi.smem_len);
            close(fd);
            return 1;
        }
        use_batch = 1;
    }
    if (setupKeyboard() != 0) {
        printf("Error setting up keyboard\n");
        if (use_batch) batch_close(&batch);
        if (rect_regs) munmap((void *)rect_regs, RECT_REGISTER_BYTES);
        munmap(fb, fi.smem_len);
        close(fd);
        return 1;
    }
    if (rect_regs) {
        memcpy(fb + RECT_FRAME_BYTES, fb, RECT_FRAME_BYTES);
        __sync_synchronize();
        scanout = scanout_open();
        if (!scanout || scanout_start(scanout, RECT_PRESENT_BASE)) {
            fprintf(stderr, "Could not start buffered FPGA presentation\n");
            if (scanout) {
                scanout_start(scanout, RECT_FB_BASE);
                munmap((void *)scanout, RECT_REGISTER_BYTES);
            }
            restoreKeyboard();
            munmap((void *)rect_regs, RECT_REGISTER_BYTES);
            munmap(fb, fi.smem_len);
            close(fd);
            return 1;
        }
    }
    signal(SIGINT, stopGame);
    signal(SIGTERM, stopGame);
    signal(SIGHUP, stopGame);
    if (argc == 1) selectTheme();
    if (stop) goto finish;
    graphics_metrics_open();
    srand((unsigned int)time(NULL));
    printf("%s Survival\n", themes[theme].name);
    printf("Music theme: %s\n", themes[theme].key);
    printf("W A S D Q E Z C = move/aim, F = attack, X / Esc = exit\n");
    fflush(stdout);

    do {
        retry = 0;
        aim_x = 1; aim_y = 0;
        resetGame(&x, &y);
        last_move = game_start;
        last_frame = game_start;
        last_spawn = game_start;
        drawScreen(x, y, aim_x, aim_y);

        while (!stop && lives > 0) {
            redraw = 0;
            while ((key = readGameKey()) != 0) {
                if (key == 'x' || key == KEY_ESCAPE) { stop = 1; break; }
                if (key == 'f') { addBullet(x, y, aim_x, aim_y); redraw = 1; continue; }
                dx = 0; dy = 0;
                if (key == 'w') dy = -1;
                else if (key == 's') dy = 1;
                else if (key == 'a') dx = -1;
                else if (key == 'd') dx = 1;
                else if (key == 'q') { dx = -1; dy = -1; }
                else if (key == 'e') { dx = 1; dy = -1; }
                else if (key == 'z') { dx = -1; dy = 1; }
                else if (key == 'c') { dx = 1; dy = 1; }
                else continue;
                aim_x = dx; aim_y = dy;
                x += dx * 3; y += dy * 3;
                if (x < 30) x = 30;
                if (x > screen_x - 30) x = screen_x - 30;
                if (y < 43) y = 43;
                if (y > screen_y - 25) y = screen_y - 25;
                redraw = 1;
            }
            if (stop) break;
            now = getTime();
            if (reloading && now - reload_start >= RELOAD_TIME) {
                reloading = 0; ammo = MAGAZINE_SIZE; redraw = 1;
            }
            if (now - last_spawn >= spawnDelay(now - game_start)) {
                spawnZombie(x, y);
                last_spawn = now;
                redraw = 1;
            }
            checkPlayerHit(x, y, now);
            if (lives == 0) break;
            if (now - last_move >= ZOMBIE_DELAY) {
                moveZombies(x, y); last_move = now; redraw = 1;
                checkPlayerHit(x, y, now);
            }
            if (lives == 0) break;
            if (now - last_frame >= 30) {
                moveBullets(); last_frame = now; redraw = 1;
            }
            if (redraw) drawScreen(x, y, aim_x, aim_y);
            usleep(10000);
        }

        if (!stop && lives == 0) {
            seconds = (getTime() - game_start) / 1000;
            drawGameOver(seconds);
            printf("\nGame Over! Time: %ld seconds, Kills: %d\n", seconds, kills);
            printf("Press R to retry or X to exit (no Enter)\n");
            while (!stop) {
                key = readGameKey();
                if (key == 'r') { retry = 1; break; }
                if (key == 'x' || key == KEY_ESCAPE) { stop = 1; break; }
                usleep(10000);
            }
        }
    } while (retry && !stop);

finish:
    restoreKeyboard();
    if (use_batch) batch_close(&batch);
    if (scanout) {
        if (scanout_start(scanout, RECT_FB_BASE)) rect_failed = 1;
        munmap((void *)scanout, RECT_REGISTER_BYTES);
    }
    if (rect_regs) munmap((void *)rect_regs, RECT_REGISTER_BYTES);
    munmap(fb, fi.smem_len);
    close(fd);
    printf("\nGame closed\n");
    return rect_failed ? 1 : 0;
}