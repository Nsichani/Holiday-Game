#!/bin/bash
# Run after the candidate ID, scanout, and /dev/gfx-batch have been verified.
set -euo pipefail

stage=${1:?Usage: run_board_frames.sh BOARD_STAGE NEW_OUTPUT_DIR [SSH_BOARD]}
output=${2:?Usage: run_board_frames.sh BOARD_STAGE NEW_OUTPUT_DIR [SSH_BOARD]}
board=${3:-root@192.168.7.1}
[[ $stage =~ ^/home/root/[a-zA-Z0-9._-]+$ ]]
mkdir "$output"

ssh -o BatchMode=yes "$board" 'test -c /dev/gfx-batch && grep gfx-batch /proc/interrupts'     > "$output/interrupts-before.txt"
files=()
for mode in logical ready display; do
    for renderer in cpu fpga-batch; do
        log="$output/$mode-$renderer.csv"
        ssh -o BatchMode=yes "$board" "cd '$stage' && ./game_frames $renderer $mode" > "$log"
        files+=("$log")
    done
done
ssh -o BatchMode=yes "$board" 'grep gfx-batch /proc/interrupts' > "$output/interrupts-after.txt"
python3 "$(dirname "$0")/summarize_frames.py" "${files[@]}" > "$output/summary.csv"
