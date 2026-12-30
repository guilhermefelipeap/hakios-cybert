#!/usr/bin/env python3
"""
tools/verify_boot_image.py — Pre-flash safety validator for cybert (MT6897).

Checks every structural invariant required by Motorola MT6897 stock LK before
a boot image is ever passed to `fastboot boot` or `fastboot flash boot_a`:
  1. File size <= 64 MiB (PGPT boot_a limit) and 4096-byte aligned.
  2. Valid Android boot header v4 (magic="ANDROID!", hdr_ver=4, hdr_size=1584,
     ramdisk_size=0, kernel_size > 0).
  3. Kernel payload is valid gzip-compressed ARM64 Linux Image with:
       - magic = "ARMd" at offset 56
       - text_offset = 0x0
       - flags = 0xa (LE, 4K pages, load anywhere)
  4. If --require-avb is set (recommended for Motorola LK):
       - Valid 64-byte AVBf v1.0 footer at end of image
       - 4096-byte aligned AVB0 vbmeta block within bounds
       - SHA-256 hash descriptor inside AVB0 matches the original boot image
"""

import argparse
import gzip
import hashlib
import io
import os
import struct
import sys

MAX_BOOT_A_SIZE = 64 * 1024 * 1024
PAGE_SIZE = 4096


def verify_image(path: str, require_avb: bool = False) -> None:
    if not os.path.isfile(path):
        raise SystemExit(f"FAIL: file not found: {path}")

    with open(path, "rb") as f:
        data = f.read()

    size = len(data)
    if size == 0 or size > MAX_BOOT_A_SIZE:
        raise SystemExit(f"FAIL: size {size} out of bounds (1..{MAX_BOOT_A_SIZE})")
    if size % PAGE_SIZE != 0:
        raise SystemExit(f"FAIL: size {size} is not 4096-byte page-aligned")

    if data[:8] != b"ANDROID!":
        raise SystemExit(f"FAIL: bad boot magic {data[:8]!r}")

    ksize, rsize, _osv, hdr_sz = struct.unpack_from("<4I", data, 8)
    hdr_ver, = struct.unpack_from("<I", data, 40)
    if hdr_ver != 4:
        raise SystemExit(f"FAIL: expected boot header v4, got v{hdr_ver}")
    if hdr_sz != 1584:
        raise SystemExit(f"FAIL: expected header_size=1584, got {hdr_sz}")
    if rsize != 0:
        raise SystemExit(f"FAIL: expected ramdisk_size=0 (kernel-only), got {rsize}")
    if ksize == 0 or PAGE_SIZE + ksize > size:
        raise SystemExit(f"FAIL: invalid kernel_size={ksize} for file size={size}")

    kblob = data[PAGE_SIZE : PAGE_SIZE + ksize]
    if kblob[:2] != b"\x1f\x8b":
        raise SystemExit("FAIL: kernel payload is not gzip-compressed (missing 1f 8b)")

    try:
        raw_kernel = gzip.GzipFile(fileobj=io.BytesIO(kblob)).read()
    except Exception as exc:
        raise SystemExit(f"FAIL: gzip decompression error: {exc}")

    if len(raw_kernel) < 64:
        raise SystemExit(f"FAIL: decompressed kernel too small ({len(raw_kernel)} bytes)")

    text_off, img_sz, flags = struct.unpack_from("<QQQ", raw_kernel, 8)
    arm_magic = raw_kernel[56:60]
    if arm_magic != b"ARMd":
        raise SystemExit(f"FAIL: missing ARM64 Image magic 'ARMd' (got {arm_magic!r})")
    if text_off != 0:
        raise SystemExit(f"FAIL: expected text_offset=0, got 0x{text_off:x}")
    if (flags & 0xf) != 0xa:
        raise SystemExit(f"FAIL: unexpected ARM64 Image flags=0x{flags:x} (expected 0xa)")

    has_avb = data[-64:-60] == b"AVBf"
    if require_avb and not has_avb:
        raise SystemExit("FAIL: --require-avb set, but AVBf footer is missing")

    if has_avb:
        magic, maj, minv, orig_sz, vb_off, vb_sz = struct.unpack_from(">4sIIQQQ", data, size - 64)
        if magic != b"AVBf" or (maj, minv) != (1, 0):
            raise SystemExit(f"FAIL: bad AVB footer {magic!r} v{maj}.{minv}")
        if orig_sz == 0 or orig_sz > vb_off:
            raise SystemExit(f"FAIL: AVB orig_sz={orig_sz} > vb_off={vb_off}")
        if vb_off % PAGE_SIZE != 0:
            raise SystemExit(f"FAIL: AVB vb_off=0x{vb_off:x} not 4K-aligned")
        if vb_off + vb_sz > size - 64:
            raise SystemExit("FAIL: AVB vbmeta overlaps footer or exceeds file")
        vb_blob = data[vb_off : vb_off + vb_sz]
        if vb_blob[:4] != b"AVB0":
            raise SystemExit(f"FAIL: bad AVB vbmeta magic {vb_blob[:4]!r}")
        expected_sha = hashlib.sha256(data[:orig_sz]).digest()
        if expected_sha not in vb_blob:
            raise SystemExit("FAIL: AVB vbmeta SHA-256 digest does not match boot image")

    file_sha = hashlib.sha256(data).hexdigest()
    avb_tag = "AVBf v1.0 + AVB0 SHA256 OK" if has_avb else "no AVB footer"
    print(
        f"OK: {os.path.basename(path)} | {size} B | boot v4 | gzip ARM64 Image "
        f"(raw={len(raw_kernel)} B, img_sz=0x{img_sz:x}) | {avb_tag} | sha256={file_sha[:16]}..."
    )


def main() -> int:
    ap = argparse.ArgumentParser(description="Pre-flash safety validator for cybert boot images")
    ap.add_argument("image", help="Path to boot image (.img)")
    ap.add_argument("--require-avb", action="store_true", help="Fail if AVBf v1.0 footer is absent")
    args = ap.parse_args()
    verify_image(args.image, require_avb=args.require_avb)
    return 0


if __name__ == "__main__":
    sys.exit(main())
