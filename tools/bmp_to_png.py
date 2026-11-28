#!/usr/bin/env python3
"""Convert the 24-bit BMP emitted by lcd_prototype to a PNG preview.

Only the Python standard library is used, so this works on a bare toolchain.
"""

from __future__ import annotations

import argparse
import struct
import zlib
from pathlib import Path


def read_bmp(path: Path) -> tuple[int, int, list[bytes]]:
    data = path.read_bytes()
    if data[:2] != b"BM":
        raise ValueError("not a BMP file")

    pixel_offset = struct.unpack_from("<I", data, 10)[0]
    width, raw_height = struct.unpack_from("<ii", data, 18)
    bits_per_pixel = struct.unpack_from("<H", data, 28)[0]
    if bits_per_pixel != 24:
        raise ValueError("only 24-bit BMP files are supported")

    height = abs(raw_height)
    row_stride = (width * 3 + 3) & ~3
    rows: list[bytes] = []
    for y in range(height):
        row = data[pixel_offset + y * row_stride : pixel_offset + y * row_stride + width * 3]
        rgb = bytearray()
        for x in range(width):
            blue, green, red = row[x * 3 : x * 3 + 3]
            rgb += bytes((red, green, blue))
        rows.append(bytes(rgb))

    if raw_height > 0:
        rows.reverse()
    return width, height, rows


def png_chunk(tag: bytes, payload: bytes) -> bytes:
    return (
        struct.pack(">I", len(payload))
        + tag
        + payload
        + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
    )


def write_png(path: Path, width: int, height: int, rows: list[bytes], scale: int) -> None:
    if scale < 1:
        raise ValueError("scale must be at least 1")

    output_rows: list[bytes] = []
    for row in rows:
        if scale == 1:
            output_rows.append(row)
        else:
            expanded = b"".join(row[x * 3 : x * 3 + 3] * scale for x in range(width))
            output_rows.extend([expanded] * scale)

    raw = b"".join(b"\x00" + row for row in output_rows)
    header = struct.pack(">IIBBBBB", width * scale, height * scale, 8, 2, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", header)
        + png_chunk(b"IDAT", zlib.compress(raw, 9))
        + png_chunk(b"IEND", b"")
    )
    path.write_bytes(png)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("input", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument(
        "--scale",
        type=int,
        default=1,
        help="integer nearest-neighbour upscale for documentation previews",
    )
    args = parser.parse_args()

    width, height, rows = read_bmp(args.input)
    write_png(args.output, width, height, rows, args.scale)
    print(f"wrote {args.output} ({width * args.scale}x{height * args.scale})")


if __name__ == "__main__":
    main()
