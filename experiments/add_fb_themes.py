#!/usr/bin/env python3
"""Generate themed variant from the already working src/halloween_fb.c."""
from pathlib import Path
p = Path("src/halloween_fb.c")
s = p.read_text()
def replace_once(old,new):
    global s
    if s.count(old)!=1: raise SystemExit("Expected exactly one occurrence: "+old)
    s=s.replace(old,new,1)
replace_once("void drawBackground(void)", """static int theme;
void drawBackground(void)""")
replace_once("    int row, col, sx, sy, x1, x2, y2, color;", """    int row, col, sx, sy, x1, x2, y2, color;
    if (theme == 1) {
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
    if (theme == 2) {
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
    }""")
replace_once("void drawPlayer(int x, int y, int dx, int dy)\n{", """void drawPlayer(int x, int y, int dx, int dy)
{
    if (theme) {
        box(x-7,y+12,x-2,y+18,0x00);
        box(x+2,y+12,x+7,y+18,0x00);
        box(x-11,y,x+11,y+10,theme==1?0xE0:0x92);
        box(x-8,y-2,x+8,y+13,theme==1?0xE0:0xFF);
        box(x-7,y+8,x+7,y+10,0x00);
        box(x-2,y+8,x+2,y+10,0xFC);
        box(x-7,y-16,x+7,y-3,theme==1?0xF1:0xB6);
        if (theme==1) {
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
        drawGun(x,y,dx,dy);
        return;
    }""")
replace_once("void drawZombie(int x, int y)\n{", """void drawZombie(int x, int y)
{
    if (theme == 1) {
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
    if (theme == 2) {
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
    }""")
replace_once("int main(void)","int main(int argc, char **argv)")
replace_once("    if (fb_init() != 0) return 1;", """    if (argc > 1) {
        if (!strcmp(argv[1], "christmas")) theme=1;
        else if (!strcmp(argv[1], "space")) theme=2;
        else if (strcmp(argv[1], "halloween")) {
            fprintf(stderr,"Usage: %s [halloween|christmas|space]\\n",argv[0]);
            return 1;
        }
    }
    if (fb_init() != 0) return 1;""")
replace_once('printf("Halloween Survival\\n");','printf("%s Survival\\n", theme==1?"Christmas":theme==2?"Space":"Halloween");')
Path("src/holiday_fb.c").write_text(s)
print("Created src/holiday_fb.c; original untouched.")
