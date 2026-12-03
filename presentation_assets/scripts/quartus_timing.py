#!/usr/bin/env python3
"""Export the original TimeQuest clock-and-corner summary records as CSV."""
import csv
from pathlib import Path
import re
import sys

if len(sys.argv) != 2:
    sys.exit("Usage: quartus_timing.py PROJECT.sta.summary > timing_by_clock.csv")
pattern = re.compile(
    r"Type\s*:\s*(.*?) Model (.*?) '(.*?)'\s*\n"
    r"Slack\s*:\s*([-+\d.]+)\s*\nTNS\s*:\s*([-+\d.]+)"
)
rows = pattern.findall(Path(sys.argv[1]).read_text())
if not rows:
    sys.exit("No TimeQuest clock-and-corner records found")
writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(("corner", "analysis", "clock", "slack_ns", "tns_ns"))
writer.writerows(rows)
