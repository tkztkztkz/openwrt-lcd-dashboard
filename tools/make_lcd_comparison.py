#!/usr/bin/env python3
"""Build docs/lcd-dashboard_comparison.png from the replacement UI samples."""

from __future__ import annotations

from pathlib import Path

import make_aa_comparison as base

ROOT = Path(__file__).resolve().parent.parent

PANELS = [
    ("4G LTE", ROOT / "out/lcd-dashboard_4g-lte.bmp", base.ACCENT),
    ("4G LTE BUSY", ROOT / "out/lcd-dashboard_4g-lte-busy.bmp", (120, 202, 255)),
    ("NO SIM", ROOT / "out/lcd-dashboard_no-service.bmp", (240, 139, 132)),
    ("WEAK SIGNAL", ROOT / "out/lcd-dashboard_weak-signal.bmp", (243, 198, 119)),
    ("CHARGING", ROOT / "out/lcd-dashboard_battery-charging.bmp", (120, 202, 255)),
    ("LOW BATTERY", ROOT / "out/lcd-dashboard_battery-low.bmp", (240, 139, 132)),
    ("NOTIFICATION", ROOT / "out/lcd-dashboard_notification.bmp", (243, 198, 119)),
    ("INCOMING CALL", ROOT / "out/lcd-dashboard_incoming-call.bmp", (240, 139, 132)),
]

COLUMNS = 4
ROWS = 2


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

    output = ROOT / "docs/lcd-dashboard_comparison.png"
    base.write_png(output, sheet)
    print(f"wrote {output} ({sheet_width}x{sheet_height})")


if __name__ == "__main__":
    main()
