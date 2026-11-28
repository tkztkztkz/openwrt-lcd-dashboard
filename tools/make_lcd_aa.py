#!/usr/bin/env python3
"""Build docs/lcd-dashboard_aa.png from the LCD AA samples."""

from __future__ import annotations

from pathlib import Path

import make_aa_comparison as base

ROOT = Path(__file__).resolve().parent.parent

PANELS = [
    ("AA OFF", ROOT / "out/lcd-dashboard_aa-off.bmp", base.MUTED),
    ("AA 0.35", ROOT / "out/lcd-dashboard_aa-035.bmp", (120, 202, 255)),
    ("AA 0.55", ROOT / "out/lcd-dashboard_aa-055.bmp", base.ACCENT),
    ("AA 1.0", ROOT / "out/lcd-dashboard_aa-10.bmp", (243, 198, 119)),
    ("AA 1.5", ROOT / "out/lcd-dashboard_aa-15.bmp", (240, 139, 132)),
]

COLUMNS = 5
ROWS = 1


def main() -> None:
    loaded = [(label, base.read_bmp(path), color) for label, path, color in PANELS]
    panel_width = loaded[0][1][0] * base.SCALE
    panel_height = loaded[0][1][1] * base.SCALE
    cell_width = panel_width
    cell_height = base.LABEL_HEIGHT + panel_height
    sheet_width = base.MARGIN * 2 + COLUMNS * cell_width + (COLUMNS - 1) * base.GAP
    sheet_height = base.MARGIN * 2 + ROWS * cell_height + (ROWS - 1) * base.GAP
    sheet = base.Image(sheet_width, sheet_height)

    for index, (label, (width, height, pixels), color) in enumerate(loaded):
        column = index % COLUMNS
        row = index // COLUMNS
        x = base.MARGIN + column * (cell_width + base.GAP)
        y = base.MARGIN + row * (cell_height + base.GAP)
        base.draw_centered_text(sheet, x + panel_width // 2, y + 4, label, 2, color)
        sheet.draw_panel(x, y + base.LABEL_HEIGHT, pixels, width, height)

    output = ROOT / "docs/lcd-dashboard_aa.png"
    base.write_png(output, sheet)
    print(f"wrote {output} ({sheet_width}x{sheet_height})")


if __name__ == "__main__":
    main()
