#!/bin/bash
set -euo pipefail

board=${1:-root@192.168.7.1}
project=$(cd "$(dirname "$0")/../.." && pwd)

staging=$(ssh -o BatchMode=yes "$board" 'mktemp -d /home/root/eneb454-render.XXXXXX')
if [[ ! $staging =~ ^/home/root/eneb454-render\.[a-zA-Z0-9]+$ ]]; then
    echo 'Unexpected remote staging directory' >&2
    exit 1
fi

tar -C "$project" -cf - src/holiday_fb.c src/fpga_rect.h src/fpga_batch.h src/fpga_scanout.h src/rect_benchmark.c \
    hardware/tools/start_scanout.c hardware/tools/capture_framebuffer.c |
    ssh -o BatchMode=yes "$board" "cd '$staging' &&
        tar -xf - &&
        gcc -O2 -std=gnu99 src/holiday_fb.c -o holiday_fb -lrt &&
        gcc -O2 -std=gnu99 src/rect_benchmark.c -o rect_benchmark -lrt &&
        gcc -O2 -std=gnu99 hardware/tools/start_scanout.c -o start_scanout -lrt &&
        gcc -O2 -std=gnu99 hardware/tools/capture_framebuffer.c -o capture_framebuffer -lrt"
printf '%s\n' "$staging"
