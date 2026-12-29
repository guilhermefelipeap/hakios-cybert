#!/usr/bin/env python3
"""
Pack an ARM64 Image.gz into an Android boot image v4 matching cybert's
stock boot.img layout (A171VVH.36-27: hdr_ver=4, hdr_size=1584,
ramdisk_size=0, 4096-byte page alignment, empty cmdline).

Off-device tool only. Does not touch any phone or vendor files.
"""

import argparse
import hashlib
import os
import struct
import sys

BOOT_MAGIC = b"ANDROID!"
BOOT_HEADER_VERSION = 4
BOOT_HEADER_SIZE = 1584
PAGE_SIZE = 4096


def align_up(n: int, align: int) -> int:
    return (n + align - 1) // align * align


def build_boot_v4(kernel_bytes: bytes, cmdline: str = "", os_version: int = 0) -> bytes:
    if not kernel_bytes:
        raise ValueError("kernel_bytes is empty")
    cmdline_bytes = cmdline.encode("ascii")
    if len(cmdline_bytes) > 1536:
        raise ValueError("cmdline exceeds 1536 bytes")

    # struct boot_img_hdr_v4 (1584 bytes):
    #   magic[8], kernel_size(u32), ramdisk_size(u32), os_version(u32),
    #   header_size(u32), reserved[4](16B), header_version(u32),
    #   cmdline[1536], signature_size(u32)
    hdr = bytearray(BOOT_HEADER_SIZE)
    struct.pack_into(
        "<8sIIII4II",
        hdr,
        0,
        BOOT_MAGIC,
        len(kernel_bytes),
        0,  # ramdisk_size = 0 (kernel-only, matches stock cybert boot.img)
        os_version,
        BOOT_HEADER_SIZE,
        0, 0, 0, 0,
        BOOT_HEADER_VERSION,
    )
    hdr[44 : 44 + len(cmdline_bytes)] = cmdline_bytes
    struct.pack_into("<I", hdr, 1580, 0)  # signature_size = 0

    out = bytearray(align_up(BOOT_HEADER_SIZE, PAGE_SIZE))
    out[:BOOT_HEADER_SIZE] = hdr
    out.extend(kernel_bytes)
    pad = align_up(len(kernel_bytes), PAGE_SIZE) - len(kernel_bytes)
    if pad:
        out.extend(b"\x00" * pad)
    return bytes(out)


def main() -> int:
    ap = argparse.ArgumentParser(description="Pack Image.gz into Android boot v4 image")
    ap.add_argument("--kernel", required=True, help="Path to Image or Image.gz")
    ap.add_argument("--out", required=True, help="Output boot_fbdiag.img path")
    ap.add_argument("--cmdline", default="", help="Optional kernel cmdline (default empty)")
    args = ap.parse_args()

    with open(args.kernel, "rb") as f:
        kdata = f.read()

    img = build_boot_v4(kdata, cmdline=args.cmdline)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "wb") as f:
        f.write(img)

    digest = hashlib.sha256(img).hexdigest()
    print(f"Packed boot v4: {args.out} ({len(img)} bytes, sha256={digest})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
