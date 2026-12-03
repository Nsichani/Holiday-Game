#!/usr/bin/env python3
"""Regenerate report tables and figures using only archived board data."""
import csv
from collections import defaultdict
from pathlib import Path
import statistics as stats
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt

ROOT = Path(__file__).resolve().parents[1]
RAW, FIGURES = ROOT / "raw", ROOT / "figures"
FIGURES.mkdir(exist_ok=True)
CPU, FPGA = "#267593", "#e46237"
plt.rcParams.update({
    "font.family": "DejaVu Sans", "font.size": 11,
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.titleweight": "bold", "axes.grid": True,
    "grid.alpha": 0.23, "axes.axisbelow": True,
    "figure.dpi": 140, "savefig.dpi": 300,
    "svg.fonttype": "none",
})


def read(path):
    with path.open(newline="") as file:
        return list(csv.DictReader(file))


def write(path, records):
    with path.open("w", newline="") as file:
        writer = csv.DictWriter(file, fieldnames=list(records[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(records)


def percentile(values, prob):
    sorted_values = sorted(values)
    index = (len(values) - 1) * prob
    low = int(index)
    high = min(low + 1, len(values) - 1)
    return sorted_values[low] + (sorted_values[high] - sorted_values[low]) * (index - low)


def summary(values):
    return dict(n=len(values), mean_ms=stats.mean(values), median_ms=stats.median(values),
                min_ms=min(values), max_ms=max(values), stdev_ms=stats.stdev(values),
                p95_ms=percentile(values, .95), p99_ms=percentile(values, .99))


def save(fig, name):
    fig.tight_layout(rect=(0, .05, 1, 1) if name == "frame_latency" else None)
    for fmt in ("png", "svg"):
        path = FIGURES / f"{name}.{fmt}"
        fig.savefig(path, bbox_inches="tight", pad_inches=.15,
                    metadata={"Date": None} if fmt == "svg" else None)
        if fmt == "svg":
            path.write_text("\n".join(line.rstrip() for line in path.read_text().splitlines()) + "\n")
    plt.close(fig)


def series_plot(title, x_label, y_label, x_labels, cpu, fpga, name):
    fig, ax = plt.subplots(figsize=(8.7, 4.7))
    positions = range(len(x_labels))
    for data, label, color in ((cpu, "CPU", CPU), (fpga, "FPGA", FPGA)):
        ax.plot(positions, data, marker="o", color=color, linewidth=2.4, label=label)
    ax.set(xticks=list(positions), xticklabels=x_labels, xlabel=x_label, ylabel=y_label,
           title=title, yscale="log")
    ax.legend(frameon=False)
    save(fig, name)


groups = defaultdict(list)
for mode in ("cpu", "fpga", "overhead"):
    for row in read(RAW / f"sweep_{mode}.csv"):
        assert int(row["mismatched_pixels"]) == 0
        key = row["series"], int(row["width"]), int(row["height"]), int(row["rectangles"])
        groups[key, mode].append(row)

sweep = {}
table = []
for (key, mode), rows in groups.items():
    assert sorted(int(r["sample"]) for r in rows) == list(range(60))
    kind, width, height, commands = key
    wall_ms = [int(r["wall_ns"])/1e6 for r in rows]
    wall = sum(int(r["wall_ns"]) for r in rows) / 1e9
    total_pixels = sum(int(r["pixels"]) for r in rows)
    cycles = stats.mean(int(r["fpga_cycles"]) for r in rows)
    result = dict(series=kind, mode=mode, width=width, height=height, rectangles=commands,
                  **summary(wall_ms), rectangles_per_s=len(rows)*commands/wall,
                  pixels_per_s=total_pixels/wall, payload_MB_per_s=4*total_pixels/wall/1e6,
                  process_cpu_pct=sum(int(r["process_cpu_ns"]) for r in rows)/wall/1e7,
                  mean_cycles=cycles if mode != "cpu" else "",
                  mean_hardware_ms=cycles/50000 if mode != "cpu" else "",
                  mean_stalled_cycles=cycles-total_pixels/len(rows) if mode != "cpu" else "",
                  accepted_pixels_per_cycle=(total_pixels/len(rows))/cycles if mode != "cpu" else "",
                  hardware_payload_MB_per_s=(total_pixels/len(rows))*200/cycles if mode != "cpu" else "",
                  mean_submit_us_per_rect=(stats.mean(int(r["submit_ns"]) for r in rows)/commands/1000
                                           if mode == "overhead" else ""),
                  mean_poll_window_us_per_rect=(stats.mean(int(r["poll_window_ns"]) for r in rows)/commands/1000
                                                if mode == "overhead" else ""))
    sweep[key, mode] = result
    table.append(result)
for (key, mode), row in sweep.items():
    row["fpga_over_cpu_wall"] = (sweep[key, "fpga"]["mean_ms"]/sweep[key, "cpu"]["mean_ms"]
                                 if mode != "overhead" else "")
write(ROOT / "rectangle_statistics.csv", table)

for kind, title, label, name in (
    ("size", "Larger rectangles improve throughput, but CPU stays ahead", "Rectangle size (10 commands per batch)", "rectangle_size"),
    ("count", "Small rectangles expose per-command overhead", "8×8 rectangles per batch", "command_count"),
):
    keys = [key for key, mode in groups if key[0] == kind and mode == "cpu"]
    series_plot(title, label, "Mean batch time (ms, log scale)",
                [f"{key[1]}×{key[2]}" if kind == "size" else str(key[3]) for key in keys],
                [sweep[key, "cpu"]["mean_ms"] for key in keys],
                [sweep[key, "fpga"]["mean_ms"] for key in keys], name)

mmio = read(RAW / "mmio_read.csv")
assert len(mmio) == 60 and len({r["status_bits"] for r in mmio}) == 1
write(ROOT / "mmio_read_statistics.csv", [
    dict(operation=kind, **{field.replace("_ms", "_ns"): value for field, value in
                           summary([int(r[key])/int(r["reads"]) for r in mmio]).items()})
    for kind, key in (("local volatile load", "host_memory_ns"),
                      ("idle FPGA status read", "mmio_status_ns"))
])

matched = []
for mode in ("cpu", "fpga"):
    rows = read(ROOT.parent / "results" / f"matched_rect_{mode}.csv")
    assert len(rows) == 32 and all(r["verified"] == "1" for r in rows)
    matched.append(summary([int(r["render_ns"])/1e6 for r in rows]))
write(ROOT / "matched_statistics.csv", [dict(mode=mode, **row)
      for mode, row in zip(("cpu", "fpga"), matched)])
fig, ax = plt.subplots(figsize=(7.3, 4.5))
bars = ax.bar(["CPU", "FPGA"], [s["mean_ms"] for s in matched], color=[CPU, FPGA], width=.53)
ax.bar_label(bars, fmt="%.3f ms", padding=5)
ax.set(title="Matched 256-rectangle batch", ylabel="Mean execution time (ms)", ylim=(0, 15))
save(fig, "matched_wall_time")

game = []
live = defaultdict(list)
scenes = defaultdict(list)
for path in sorted(RAW.glob("*_*.csv")):
    if not path.name.startswith(("fixed_", "live_")):
        continue
    kind, theme, mode, trial = path.stem.split("_")
    all_rows = read(path)
    rows = all_rows[5:]
    if kind == "fixed":
        assert len(rows) == 60
        assert all(row["alive_zombies"] == "12" and row["active_bullets"] == "4" for row in rows)
    else:
        assert len(rows) >= 60
    latency = [float(r["render_wall_ms"]) for r in rows]
    elapsed = float(rows[-1]["elapsed_ms"]) - float(rows[0]["elapsed_ms"])
    cpu = float(rows[-1]["process_cpu_elapsed_ms"]) - float(rows[0]["process_cpu_elapsed_ms"])
    row = dict(series=kind, theme=theme, mode=mode, trial=trial, **summary(latency),
               render_calls_per_s=(len(rows)-1)*1000/elapsed if kind == "live" else "",
               rendering_only_fps=1000/stats.mean(latency),
               game_cpu_pct=100*cpu/elapsed if kind == "live" else "",
               render_cpu_pct=100*sum(float(r["render_cpu_ms"]) for r in rows)/sum(latency),
               mean_present_ms=stats.mean(float(r["present_wall_ms"]) for r in rows),
               mean_box_calls=stats.mean(int(r["box_commands"]) for r in rows),
               mean_line_calls=stats.mean(int(r["line_commands"]) for r in rows),
               mean_zombies=stats.mean(int(r["alive_zombies"]) for r in rows),
               mean_hw_commands=stats.mean(int(r["hw_commands"]) for r in rows),
               mean_hw_pixels=stats.mean(int(r["hw_pixels"]) for r in rows),
               mean_hw_cycles=stats.mean(int(r["hw_cycles"]) for r in rows))
    game.append(row)
    if kind == "live":
        live[theme, mode].append(row)
    else:
        scenes[theme, mode] = latency
write(ROOT / "gameplay_statistics.csv", game)
themes = ("halloween", "christmas", "space")
assert all(len(live[theme, mode]) == 3 for theme in themes for mode in ("cpu", "fpga"))
fig, ax = plt.subplots(figsize=(8.5, 4.6))
for offset, mode, color in ((-.19, "cpu", CPU), (.19, "fpga", FPGA)):
    values = [stats.mean(t["render_calls_per_s"] for t in live[theme, mode]) for theme in themes]
    bars = ax.bar([i+offset for i in range(3)], values, .35, label=mode.upper(), color=color)
    ax.bar_label(bars, fmt="%.1f", padding=4)
ax.set(xticks=range(3), xticklabels=[t.title() for t in themes], title="Gameplay render rate across themes",
       ylabel="Completed frame renders per second", ylim=(0, 42))
ax.legend(frameon=False)
save(fig, "gameplay_fps")

fig, axes = plt.subplots(1, 2, figsize=(10.2, 4.7))
for ax, mode, color in zip(axes, ("cpu", "fpga"), (CPU, FPGA)):
    data = [scenes[theme, mode] for theme in themes]
    for index, values in enumerate(data):
        low, q1, middle, q3, high = [percentile(values, p) for p in (.05, .25, .5, .75, .95)]
        ax.vlines(index, low, high, color=color, linewidth=2)
        ax.vlines(index, q1, q3, color=color, linewidth=8, alpha=.82)
        ax.scatter(index, middle, color=color, edgecolor="white", zorder=3, s=85)
        ax.annotate(f"{middle:.2f}", (index, middle), xytext=(12, 0),
                    textcoords="offset points", va="center", fontsize=9, color=color)
    ax.set(xticks=range(3), xticklabels=[t.title() for t in themes],
           title=mode.upper(), ylabel="Frame render time (ms)", xlim=(-.4, 2.55))
    ax.margins(y=.20)
fig.suptitle("Controlled frame latency by theme", fontweight="bold")
fig.text(.5, .01, "Dot = median · Thick range = p25–p75 · Thin range = p5–p95 · Panel scales differ",
         ha="center", fontsize=9)
fig.subplots_adjust(bottom=.14)
save(fig, "frame_latency")

overhead = [row for row in table if row["mode"] == "overhead"]
fig, (small, large) = plt.subplots(1, 2, figsize=(10.4, 4.6), gridspec_kw={"width_ratios": [1.45, 1]})
for ax, entries in ((small, overhead[:2]), (large, overhead[2:])):
    for index, row in enumerate(entries):
        commands = row["rectangles"]
        wall_us = 1000*row["mean_ms"]/commands
        submit = row["mean_submit_us_per_rect"]
        poll = row["mean_poll_window_us_per_rect"]
        residual = max(0, wall_us-submit-poll)
        ax.bar(index, submit, color=CPU, label="Submit window" if index == 0 else None)
        ax.bar(index, poll, bottom=submit, color=FPGA, label="Completion window" if index == 0 else None)
        ax.bar(index, residual, bottom=submit+poll, color="#99a4af", label="Other host work" if index == 0 else None)
        hardware = 1000*row["mean_hardware_ms"]/commands
        ax.scatter(index, hardware, marker="D", color="#13252f", zorder=4,
                   label="Hardware cycles converted to time" if index == 0 else None)
        ax.text(index, wall_us*1.02, f"{wall_us:.2f}", ha="center")
    ax.set(xticks=range(len(entries)), xticklabels=[f'{r["width"]}×{r["height"]}' for r in entries],
           ylabel="Mean time per rectangle (µs)", ylim=(0, ax.get_ylim()[1] * 1.16))
small.legend(loc="upper left", frameon=False, fontsize=8)
fig.suptitle("Submission and completion windows overlap hardware execution", fontweight="bold")
save(fig, "timing_overhead")

import re
resource_keys = {
    "Logic utilization (in ALMs)": "ALMs", "Total block memory bits": "Block RAM bits",
    "Total RAM Blocks": "M10K blocks", "Total DSP Blocks": "DSP blocks",
    "Total pins": "Pins", "Total PLLs": "PLLs", "Total DLLs": "DLLs",
}
fit = (ROOT / "reports/verified-build/DE10_NANO_SOC_FB.fit.summary").read_text()
resources = []
for line in fit.splitlines():
    name, _, value = line.partition(":")
    name = name.strip()
    m = re.match(r"\s*([\d,]+) / ([\d,]+)", value)
    if name in resource_keys and m:
        used, capacity = [int(n.replace(",", "")) for n in m.groups()]
        resources.append(dict(resource=resource_keys[name], used=used, capacity=capacity,
                              utilization_pct=100*used/capacity))
write(ROOT / "hardware_resources.csv", resources)
fig, ax = plt.subplots(figsize=(9, 4.6))
percentages = [r["utilization_pct"] for r in resources]
bars = ax.barh([r["resource"] for r in resources], percentages, color=CPU)
ax.invert_yaxis()
ax.bar_label(bars, labels=[f'{r["used"]:,} / {r["capacity"]:,} ({r["utilization_pct"]:.1f}%)'
                           for r in resources], padding=6)
ax.set(title="Verified image utilization is for the whole FPGA design",
       xlabel="Share of available device resource (%)", xlim=(0, 80))
save(fig, "hardware_utilization")
