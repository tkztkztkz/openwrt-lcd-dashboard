#!/usr/bin/env python3
"""Build docs/aa_comparison.png from the AA sample BMPs in out/.

The sheet is intentionally generated with only the Python standard library.
"""

from __future__ import annotations

import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SCALE = 2
MARGIN = 16
GAP = 16
LABEL_HEIGHT = 26
COLUMNS = 3

BACKGROUND = (10, 18, 24)
PANEL_BORDER = (52, 73, 84)
TEXT = (234, 243, 246)
MUTED = (140, 160, 170)
ACCENT = (120, 216, 162)

# 5 x 7 pixel font. Only the characters used by the comparison labels.
FONT = {
    " ": ("00000",) * 7,
    "A": ("01110", "10001", "10001", "11111", "10001", "10001", "10001"),
    "B": ("11110", "10001", "10001", "11110", "10001", "10001", "11110"),
    "C": ("01110", "10001", "10000", "10000", "10000", "10001", "01110"),
    "D": ("11110", "10001", "10001", "10001", "10001", "10001", "11110"),
    "E": ("11111", "10000", "10000", "11110", "10000", "10000", "11111"),
    "F": ("11111", "10000", "10000", "11110", "10000", "10000", "10000"),
    "G": ("01110", "10001", "10000", "10111", "10001", "10001", "01110"),
    "H": ("10001", "10001", "10001", "11111", "10001", "10001", "10001"),
    "I": ("01110", "00100", "00100", "00100", "00100", "00100", "01110"),
    "K": ("10001", "10010", "10100", "11000", "10100", "10010", "10001"),
    "L": ("10000", "10000", "10000", "10000", "10000", "10000", "11111"),
    "M": ("10001", "11011", "10101", "10101", "10001", "10001", "10001"),
    "N": ("10001", "11001", "10101", "10011", "10001", "10001", "10001"),
    "O": ("01110", "10001", "10001", "10001", "10001", "10001", "01110"),
    "P": ("11110", "10001", "10001", "11110", "10000", "10000", "10000"),
    "R": ("11110", "10001", "10001", "11110", "10100", "10010", "10001"),
    "S": ("01111", "10000", "10000", "01110", "00001", "00001", "11110"),
    "T": ("11111", "00100", "00100", "00100", "00100", "00100", "00100"),
    "U": ("10001", "10001", "10001", "10001", "10001", "10001", "01110"),
    "V": ("10001", "10001", "10001", "10001", "10001", "01010", "00100"),
    "W": ("10001", "10001", "10001", "10101", "10101", "10101", "01010"),
    "X": ("10001", "10001", "01010", "00100", "01010", "10001", "10001"),
    "Y": ("10001", "10001", "01010", "00100", "00100", "00100", "00100"),
    "0": ("01110", "10001", "10011", "10101", "11001", "10001", "01110"),
    "1": ("00100", "01100", "00100", "00100", "00100", "00100", "01110"),
    "2": ("01110", "10001", "00001", "00010", "00100", "01000", "11111"),
    "3": ("01110", "10001", "00001", "00110", "00001", "10001", "01110"),
    "4": ("00010", "00110", "01010", "10010", "11111", "00010", "00010"),
    "5": ("11111", "10000", "11110", "00001", "00001", "10001", "01110"),
    "6": ("00110", "01000", "10000", "11110", "10001", "10001", "01110"),
    "7": ("11111", "00001", "00010", "00100", "01000", "01000", "01000"),
    "8": ("01110", "10001", "10001", "01110", "10001", "10001", "01110"),
    "9": ("01110", "10001", "10001", "01111", "00001", "00010", "01100"),
    ".": ("00000", "00000", "00000", "00000", "00000", "00110", "00110"),
    "=": ("00000", "11111", "00000", "11111", "00000", "00000", "00000"),
    "(": ("00010", "00100", "01000", "01000", "01000", "00100", "00010"),
    ")": ("01000", "00100", "00010", "00010", "00010", "00100", "01000"),
}

PANELS = [
    ("AA OFF", ROOT / "out/lcd_128x128_aa-off.bmp"),
    ("AA 0.5", ROOT / "out/lcd_128x128_aa-crisp.bmp"),
    ("AA 1.0", ROOT / "out/lcd_128x128_aa-on.bmp"),
    ("AA 1.5", ROOT / "out/lcd_128x128_aa-soft.bmp"),
    ("AA 2.0", ROOT / "out/lcd_128x128_aa-very-soft.bmp"),
]


def read_bmp(path: Path) -> tuple[int, int, list[bytes]]:
    data = path.read_bytes()
    if data[:2] != b"BM":
        raise ValueError(f"not a BMP: {path}")
    pixel_offset = struct.unpack_from("<I", data, 10)[0]
    width, raw_height = struct.unpack_from("<ii", data, 18)
    bits_per_pixel = struct.unpack_from("<H", data, 28)[0]
    if bits_per_pixel != 24:
        raise ValueError(f"expected 24-bit BMP: {path}")
    height = abs(raw_height)
    stride = (width * 3 + 3) & ~3
    rows: list[bytes] = []
    for y in range(height):
        source = data[pixel_offset + y * stride : pixel_offset + y * stride + width * 3]
        rgb = bytearray()
        for x in range(width):
            blue, green, red = source[x * 3 : x * 3 + 3]
            rgb += bytes((red, green, blue))
        rows.append(bytes(rgb))
    if raw_height > 0:
        rows.reverse()
    return width, height, rows


class Image:
    def __init__(self, width: int, height: int) -> None:
        self.width = width
        self.height = height
        self.pixels = bytearray(BACKGROUND * (width * height))

    def set_pixel(self, x: int, y: int, color: tuple[int, int, int]) -> None:
        if 0 <= x < self.width and 0 <= y < self.height:
            i = (y * self.width + x) * 3
            self.pixels[i : i + 3] = bytes(color)

    def fill_rect(self, x: int, y: int, width: int, height: int, color: tuple[int, int, int]) -> None:
        for yy in range(y, y + height):
            for xx in range(x, x + width):
                self.set_pixel(xx, yy, color)

    def draw_panel(self, x: int, y: int, rows: list[bytes], width: int, height: int) -> None:
        self.fill_rect(x - 1, y - 1, width + 2, height + 2, PANEL_BORDER)
        for source_y, row in enumerate(rows):
            for source_x in range(width):
                color = tuple(row[source_x * 3 : source_x * 3 + 3])
                for sy in range(SCALE):
                    for sx in range(SCALE):
                        self.set_pixel(x + source_x * SCALE + sx, y + source_y * SCALE + sy, color)


def text_width(text: str, scale: int) -> int:
    if not text:
        return 0
    return len(text) * 6 * scale - scale


def draw_text(
    image: Image,
    x: int,
    y: int,
    text: str,
    scale: int,
    color: tuple[int, int, int],
) -> None:
    pen = x
    for character in text.upper():
        glyph = FONT.get(character, FONT[" "])
        for row_index, row in enumerate(glyph):
            for column_index, bit in enumerate(row):
                if bit == "1":
                    image.fill_rect(
                        pen + column_index * scale,
                        y + row_index * scale,
                        scale,
                        scale,
                        color,
                    )
        pen += 6 * scale


def draw_centered_text(
    image: Image, center_x: int, y: int, text: str, scale: int, color: tuple[int, int, int]
) -> None:
    draw_text(image, center_x - text_width(text, scale) // 2, y, text, scale, color)


def write_png(path: Path, image: Image) -> None:
    raw = b"".join(
        b"\x00" + bytes(image.pixels[y * image.width * 3 : (y + 1) * image.width * 3])
        for y in range(image.height)
    )
    header = struct.pack(">IIBBBBB", image.width, image.height, 8, 2, 0, 0, 0)

    def chunk(tag: bytes, payload: bytes) -> bytes:
        return (
            struct.pack(">I", len(payload))
            + tag
            + payload
            + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
        )

    path.write_bytes(
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", header)
        + chunk(b"IDAT", zlib.compress(raw, 9))
        + chunk(b"IEND", b"")
    )


def main() -> None:
    loaded = [(label, read_bmp(path)) for label, path in PANELS]
    panel_width = loaded[0][1][0] * SCALE
    panel_height = loaded[0][1][1] * SCALE
    cell_width = panel_width
    cell_height = LABEL_HEIGHT + panel_height
    rows = 2
    sheet_width = MARGIN * 2 + COLUMNS * cell_width + (COLUMNS - 1) * GAP
    sheet_height = MARGIN * 2 + rows * cell_height + (rows - 1) * GAP
    sheet = Image(sheet_width, sheet_height)

    for index, (label, (width, height, pixels)) in enumerate(loaded):
        column = index % COLUMNS
        row = index // COLUMNS
        x = MARGIN + column * (cell_width + GAP)
        y = MARGIN + row * (cell_height + GAP)
        color = ACCENT if index == 2 else TEXT
        draw_centered_text(sheet, x + panel_width // 2, y + 4, label, 2, color)
        sheet.draw_panel(x, y + LABEL_HEIGHT, pixels, width, height)

    legend_x = MARGIN + 2 * (cell_width + GAP)
    legend_y = MARGIN + cell_height + GAP
    draw_centered_text(sheet, legend_x + panel_width // 2, legend_y + 50, "AA RAMP", 2, MUTED)
    draw_centered_text(
        sheet, legend_x + panel_width // 2, legend_y + 82, "LOWER = SHARPER", 2, TEXT
    )
    draw_centered_text(
        sheet, legend_x + panel_width // 2, legend_y + 114, "SAME 128X128 UI", 2, MUTED
    )

    output = ROOT / "docs/aa_comparison.png"
    write_png(output, sheet)
    print(f"wrote {output} ({sheet_width}x{sheet_height})")


if __name__ == "__main__":
    main()
