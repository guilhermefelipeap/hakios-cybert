#!/usr/bin/env python3
"""
Create a deterministic synthetic read-only raw disk image for VirtIO DMA
transfer verification on QEMU virt (zero Apple or vendor data).

Every 8-byte little-endian word at byte offset `off` equals:
    mix64(seed ^ (off >> 3))
so any swapped page, wrong offset, partial DMA, or stale buffer fails
byte-exact verification.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import struct
from pathlib import Path

DEFAULT_BYTES = 16 * 1024 * 1024  # 16 MiB (>= 13,549,568-byte Cybert frame)
DEFAULT_SEED = 0x435942455254444D  # "CYBERTDM"
FRAME_BYTES = 4992 * 2712          # 13,538,304 (rounds to 13,549,568 @ 16 KiB)
MASK64 = 0xFFFFFFFFFFFFFFFF


def mix64(x: int) -> int:
    x = (x + 0x9E3779B97F4A7C15) & MASK64
    x = ((x ^ (x >> 30)) * 0xBF58476D1CE4E5B9) & MASK64
    x = ((x ^ (x >> 27)) * 0x94D049BB133111EB) & MASK64
    return (x ^ (x >> 31)) & MASK64


def expected_word(byte_offset: int, seed: int = DEFAULT_SEED) -> int:
    if byte_offset < 0 or (byte_offset & 7) != 0:
        raise ValueError(f"byte_offset must be non-negative and 8-byte aligned: {byte_offset}")
    return mix64(seed ^ (byte_offset >> 3))


def generate_bytes(size: int, seed: int = DEFAULT_SEED) -> bytes:
    if size <= 0 or (size % 4096) != 0:
        raise ValueError(f"size must be a positive multiple of 4096: {size}")
    count = size // 8
    out = bytearray(size)
    pack_into = struct.pack_into
    for i in range(count):
        pack_into("<Q", out, i * 8, mix64(seed ^ i))
    return bytes(out)


def write_image(path: Path, size: int = DEFAULT_BYTES, seed: int = DEFAULT_SEED) -> dict:
    path = Path(path)
    if size <= 0 or (size % 4096) != 0:
        raise ValueError(f"size must be a positive multiple of 4096: {size}")
    path.parent.mkdir(parents=True, exist_ok=True)
    chunk_bytes = 64 * 1024
    digest = hashlib.sha256()
    with path.open("wb") as f:
        for base in range(0, size, chunk_bytes):
            cur = min(chunk_bytes, size - base)
            buf = bytearray(cur)
            base_idx = base // 8
            for i in range(cur // 8):
                struct.pack_into("<Q", buf, i * 8, mix64(seed ^ (base_idx + i)))
            digest.update(buf)
            f.write(buf)
    return {
        "path": str(path),
        "bytes": size,
        "sectors_512": size // 512,
        "subpages_4k": size // 4096,
        "pages_16k": size // 16384,
        "seed_hex": f"0x{seed:016x}",
        "sha256": digest.hexdigest(),
        "scope": "Synthetic read-only pattern for QEMU VirtIO DMA test; zero vendor data",
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="Generate synthetic read-only VirtIO DMA test image.")
    ap.add_argument("output", type=Path, help="Output raw image path (keep outside Git)")
    ap.add_argument("--bytes", type=int, default=DEFAULT_BYTES, help="Image size (multiple of 4096)")
    ap.add_argument("--seed", type=lambda s: int(s, 0), default=DEFAULT_SEED, help="64-bit seed")
    args = ap.parse_args()
    meta = write_image(args.output, size=args.bytes, seed=args.seed)
    print(json.dumps(meta, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
