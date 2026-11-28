#!/usr/bin/env python3
"""Build docs/lcd-dashboard_font.png from vector/auto font samples."""

from __future__ import annotations

from pathlib import Path

import make_aa_comparison as base

ROOT = Path(__file__).resolve().parent.parent

PANELS = [
    ("VECTOR AA ON", ROOT / "out/lcd-dashboard_font-vector.bmp", base.MUTED),
    ("AUTO BITMAP 7PX", ROOT / "out/lcd-dashboard_font-auto.bmp", base.ACCENT),
]

MARGIN = 16
GAP = 20
LABEL_HEIGHT = 26


def main() -> None:
    base.SCALE = 4
    loaded = [(label, base.read_bmp(path), color) for label, path, color in PANELS]
    panel_width = loaded[0][1][0] * base.SCALE
    panel_height = loaded[0][1][1] * base.SCALE
    sheet_width = MARGIN * 2 + len(loaded) * panel_width + (len(loaded) - 1) * GAP
    sheet_height = MARGIN * 2 + LABEL_HEIGHT + panel_height
    sheet = base.Image(sheet_width, sheet_height)

    for index, (label, (width, height, pixels), color) in enumerate(loaded):
        x = MARGIN + index * (panel_width + GAP)
        base.draw_centered_text(
            sheet, x + panel_width // 2, MARGIN + 4, label, 2, color
        )
        sheet.draw_panel(x, MARGIN + LABEL_HEIGHT, pixels, width, height)

    output = ROOT / "docs/lcd-dashboard_font.png"
    base.write_png(output, sheet)
    print(f"wrote {output} ({sheet_width}x{sheet_height})")


if __name__ == "__main__":
    main()
