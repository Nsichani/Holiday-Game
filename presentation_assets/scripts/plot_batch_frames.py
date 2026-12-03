#!/usr/bin/env python3
"""Render measured group medians from the physical board summary."""
import csv
from html import escape
from pathlib import Path

ASSETS = Path(__file__).resolve().parents[1]
with (ASSETS / "batch_frame_statistics.csv").open() as stream:
    rows = list(csv.DictReader(stream))

for target, title in (
    ("logical", "Logical rasterization"),
    ("ready", "Display-ready frame preparation"),
    ("display", "Consecutive frames with display backpressure"),
):
    selected = [row for row in rows if row["target"] == target]
    groups = {}
    for row in selected:
        key = (row["theme"], int(row["enemies"]))
        groups.setdefault(key, {})[row["backend"]] = float(row["median_ms"])
    if len(groups) != 16 or any(set(values) != {"cpu", "fpga-batch"} for values in groups.values()):
        raise ValueError(f"Incomplete comparison for {target}")
    maximum = max(value for group in groups.values() for value in group.values())
    width = 640
    start = 150
    colors = {"cpu": "#267593", "fpga-batch": "#d45c36"}
    parts = [
        '<svg xmlns="http://www.w3.org/2000/svg" width="900" height="720" viewBox="0 0 900 720" role="img">',
        f"<title>{escape(title)} measured on the DE10-Nano</title>",
        '<rect width="900" height="720" fill="white"/>',
        '<g font-family="sans-serif" fill="#152937">',
        f'<text x="30" y="35" font-size="23" font-weight="bold">{escape(title)}</text>',
        '<text x="30" y="60" font-size="13">Median milliseconds per frame · 60 samples per backend per scene group</text>',
    ]
    for index, (backend, label) in enumerate((("cpu", "CPU"), ("fpga-batch", "FPGA batch"))):
        x = 30 + 90 * index
        parts.append(f'<rect x="{x}" y="76" width="13" height="13" fill="{colors[backend]}"/>')
        parts.append(f'<text x="{x+19}" y="87" font-size="13">{label}</text>')
    for index, ((theme, enemies), values) in enumerate(sorted(groups.items())):
        y = 104 + 37 * index
        parts.append(f'<text x="30" y="{y+17}" font-size="13">{escape(theme)} · {enemies}</text>')
        for offset, backend in enumerate(("cpu", "fpga-batch")):
            value = values[backend]
            bar = width * value / maximum
            top = y + 14 * offset
            parts.append(f'<rect x="{start}" y="{top}" width="{bar:.2f}" height="10" fill="{colors[backend]}"/>')
            parts.append(f'<text x="{start+bar+6:.2f}" y="{top+9}" font-size="11">{value:.3f}</text>')
    parts.extend(("</g>", "</svg>"))
    (ASSETS / "figures" / f"batch_{target}_latency.svg").write_text("\n".join(parts) + "\n")
