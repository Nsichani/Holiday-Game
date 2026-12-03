#!/bin/bash
# Requires the approved accelerator boot and idle HDMI framebuffer.
set -euo pipefail

project=$(cd "$(dirname "$0")/../.." && pwd)
output=${1:?Usage: run_board_validation.sh NEW_OUTPUT_DIRECTORY [SSH_BOARD]}
board=${2:-root@192.168.7.1}
mkdir "$output"
output=$(cd "$output" && pwd)

stage=$("$project/hardware/tools/stage_userspace.sh" "$board")
ssh -o BatchMode=yes "$board" "cd '$stage' && ./rect_benchmark probe"
ssh -o BatchMode=yes "$board" "cd '$stage' && mkdir -p presentation_assets/scripts"
ssh -o BatchMode=yes "$board" "cd '$stage' &&
    cat > presentation_assets/scripts/rectangle_sweep.c &&
    gcc -O2 -std=gnu99 presentation_assets/scripts/rectangle_sweep.c -o rectangle_sweep -lrt"     < "$project/presentation_assets/scripts/rectangle_sweep.c"

ssh -o BatchMode=yes "$board" "cd '$stage' &&
    cat > presentation_assets/scripts/mmio_read_probe.c &&
    gcc -O2 -std=gnu99 presentation_assets/scripts/mmio_read_probe.c -o mmio_read_probe -lrt &&
    ./mmio_read_probe" < "$project/presentation_assets/scripts/mmio_read_probe.c" > "$output/mmio_read.csv"

python3 "$project/presentation_assets/scripts/instrument_game.py"     "$project/src/holiday_fb.c" "$output/game_instrumented.c"
ssh -o BatchMode=yes "$board" "cd '$stage' &&
    cat > src/game_instrumented.c &&
    gcc -O2 -std=gnu99 src/game_instrumented.c -o game_instrumented -lrt"     < "$output/game_instrumented.c"

ssh -o BatchMode=yes "$board" "cd '$stage' && sh -s" <<'REMOTE'
set -e
pids=$(pidof X Xorg || :)
if [ -n "$pids" ]; then
    trap 'kill -CONT $pids' EXIT
    trap 'exit 1' HUP INT TERM
    kill -STOP $pids
fi
for mode in cpu fpga overhead; do
    ./rectangle_sweep "$mode" > "sweep_$mode.csv"
done
REMOTE

for mode in cpu fpga overhead; do
    ssh -o BatchMode=yes "$board" "cat '$stage/sweep_$mode.csv'" > "$output/sweep_$mode.csv"
done
python3 "$project/presentation_assets/scripts/gameplay_runs.py" --board "$board" --fixed "$stage" "$output"
python3 "$project/presentation_assets/scripts/gameplay_runs.py" --board "$board" "$stage" "$output"
