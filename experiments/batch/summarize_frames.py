#!/usr/bin/env python3
"""Summarize matched physical-board benchmark CSV data after readback succeeds."""
import csv
from collections import defaultdict
from pathlib import Path
import statistics
import sys

groups = defaultdict(dict)
for file in sys.argv[1:]:
    with Path(file).open() as stream:
        for row in csv.DictReader(stream):
            key = (row["target"], row["theme"], int(row["enemies"]), row["backend"])
            sample = int(row["sample"])
            if sample in groups[key]:
                raise SystemExit(f"Duplicate sample {key} {sample}")
            groups[key][sample] = {field: int(row[field]) for field in
                                   ("wall_ns", "cpu_ns", "cycles", "pixels", "irq_events",
                                    "prior_flip_wait_ns", "upload_ns", "completion_wait_ns")}

writer = csv.writer(sys.stdout, lineterminator="\n")
writer.writerow(("target", "theme", "enemies", "backend", "samples", "median_ms",
                 "mean_ms", "min_ms", "max_ms", "p95_ms", "p99_ms", "stdev_ms", "cpu_pct", "mean_fabric_cycles",
                 "mean_logical_writes", "interrupts", "mean_prior_flip_wait_ms",
                 "mean_upload_ms", "mean_completion_wait_ms", "logical_pixels_per_second",
                 "logical_write_MB_per_second", "median_frame_rate_capacity",
                 "cpu_over_fpga_median"))
for key, results in sorted(groups.items()):
    if sorted(results) != list(range(60)):
        raise SystemExit(f"Incomplete samples for {key}")
    wall = [row["wall_ns"] / 1e6 for row in results.values()]
    med = statistics.median(wall)
    irq = sum(row["irq_events"] for row in results.values())
    if irq != (len(wall) if key[-1] == "fpga-batch" else 0):
        raise SystemExit(f"Unexpected interrupt count for {key}")
    cpu = groups.get((*key[:3], "cpu"))
    ratio = ""
    if cpu and key[-1] == "fpga-batch":
        ratio = statistics.median(row["wall_ns"] for row in cpu.values()) / (med * 1e6)
    percentiles = statistics.quantiles(wall, n=100, method="inclusive")
    writes = sum(row["pixels"] for row in results.values())
    pixel_rate = writes * 1000 / sum(wall) if key[-1] == "fpga-batch" else ""
    writer.writerow((*key, len(wall), med, statistics.mean(wall), min(wall), max(wall),
                    percentiles[94], percentiles[98],
                    statistics.stdev(wall),
                    sum(row["cpu_ns"] for row in results.values()) / (sum(wall) * 10000),
                    statistics.mean(row["cycles"] for row in results.values()),
                    statistics.mean(row["pixels"] for row in results.values()), irq,
                    statistics.mean(row["prior_flip_wait_ns"] for row in results.values()) / 1e6,
                    statistics.mean(row["upload_ns"] for row in results.values()) / 1e6,
                    statistics.mean(row["completion_wait_ns"] for row in results.values()) / 1e6,
                    pixel_rate, pixel_rate / 1e6 if pixel_rate != "" else "",
                    1000 / med, ratio))
