#!/usr/bin/env python3
"""
Convert a raw XRGB8888 (little-endian 32-bit pixels) framebuffer dump
captured from QEMU AArch64 into a standard RGB PNG image (zero external deps).
"""

import argparse
import struct
import sys
import zlib


def png_chunk(ctype: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(ctype + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + ctype + data + struct.pack(">I", crc)


def xrgb8888_to_png(raw: bytes, width: int, height: int) -> bytes:
    expected = width * height * 4
    if len(raw) != expected:
        raise ValueError(f"Expected {expected} bytes, got {len(raw)}")

    rows = bytearray()
    for y in range(height):
        rows.append(0)  # PNG filter type 0 (None)
        base = y * width * 4
        for x in range(width):
            off = base + x * 4
            # Little-endian 0x00RRGGBB -> bytes [B, G, R, X]
            b, g, r = raw[off], raw[off + 1], raw[off + 2]
            rows.extend((r, g, b))

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)  # 8-bit RGB
    idat = zlib.compress(bytes(rows), level=6)
    return (
        b"\x89PNG\r\n\x1a\n"
        + png_chunk(b"IHDR", ihdr)
        + png_chunk(b"IDAT", idat)
        + png_chunk(b"IEND", b"")
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="Convert XRGB8888 raw dump to PNG")
    ap.add_argument("--in", dest="in_path", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--width", type=int, default=640)
    ap.add_argument("--height", type=int, default=360)
    args = ap.parse_args()

    with open(args.in_path, "rb") as f:
        raw = f.read()

    png = xrgb8888_to_png(raw, args.width, args.height)
    with open(args.out, "wb") as f:
        f.write(png)
    print(f"Wrote PNG screenshot: {args.out} ({len(png)} bytes, {args.width}x{args.height})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
