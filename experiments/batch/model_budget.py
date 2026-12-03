#!/usr/bin/env python3
"""Model assumptions in CSV. This script contains no physical measurements."""
import argparse
import csv
import math
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--clock-mhz", type=float, default=50)
parser.add_argument("--cycles-per-ddr-read", type=float, nargs="+", default=[8, 16, 32])
parser.add_argument("--commands", type=int, nargs="+", default=[1, 250, 500, 1000])
parser.add_argument("--extra-spans-per-command", type=int, default=12)
args = parser.parse_args()

writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(("kind", "commands", "cycles_per_ddr_read", "span_cycles",
                 "estimated_fabric_ms", "excluded"))
for count in args.commands:
    spans = 240 * math.ceil(320 / 16) + (count - 1) * args.extra_spans_per_command
    for latency in args.cycles_per_ddr_read:
        cycles = spans + count * (2 * latency + 1)
        writer.writerow(("MODEL", count, latency, spans, round(cycles / args.clock_mhz / 1000, 4),
                         "host packing/upload/IRQ delivery and display scheduling"))
