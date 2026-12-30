#!/usr/bin/env python3
"""
Append an unsigned AVB 2.0 (AVB0 vbmeta + SHA-256 HashDescriptor + AVBf v1.0
64-byte footer) to an Android boot v4 image.

Motivation (docs/LOADER-STUDY.md): MediaTek MT6897 stock LK checks for a valid
AVB footer/vbmeta structure on boot_a even when unlocked. Stock cybert boot.img
(A171VVH.36-27) carries an AVBf v1.0 footer at the end of the image.

Off-device tool only. Zero vendor or Apple files.
"""

import argparse
import hashlib
import os
import struct
import sys

AVB_MAGIC = b"AVB0"
AVB_FOOTER_MAGIC = b"AVBf"
AVB_FOOTER_SIZE = 64
AVB_VBMETA_HEADER_SIZE = 256
AVB_DESCRIPTOR_TAG_HASH = 2
PAGE_SIZE = 4096


def align_up(n: int, align: int) -> int:
    return (n + align - 1) // align * align


def build_hash_descriptor(image_bytes: bytes, partition_name: str = "boot") -> bytes:
    pname = partition_name.encode("ascii")
    digest = hashlib.sha256(image_bytes).digest()
    salt = b""
    hash_alg = b"sha256".ljust(32, b"\x00")

    # AvbHashDescriptor body after 16-byte (tag, num_bytes_following) header:
    #   image_size (Q), hash_algorithm[32], partition_name_len (I),
    #   salt_len (I), digest_len (I), flags (I), reserved[60]
    fixed = struct.pack(
        ">Q32sIIII60s",
        len(image_bytes),
        hash_alg,
        len(pname),
        len(salt),
        len(digest),
        0,
        b"\x00" * 60,
    )
    body = fixed + pname + salt + digest
    padded_len = align_up(len(body), 8)
    body += b"\x00" * (padded_len - len(body))
    return struct.pack(">QQ", AVB_DESCRIPTOR_TAG_HASH, len(body)) + body


def build_vbmeta_blob(image_bytes: bytes, partition_name: str = "boot") -> bytes:
    desc = build_hash_descriptor(image_bytes, partition_name=partition_name)
    aux_size = align_up(len(desc), 64)
    aux = desc + b"\x00" * (aux_size - len(desc))

    release = b"hakios-cybert avb_footer 1.0".ljust(48, b"\x00")
    hdr = struct.pack(
        ">4sIIQQIQQQQQQQQQQQII48s80s",
        AVB_MAGIC,
        1, 0,             # required_libavb_version 1.0
        0,                # authentication_data_block_size (unsigned)
        aux_size,         # auxiliary_data_block_size
        0,                # AVB_ALGORITHM_TYPE_NONE
        0, 0, 0, 0,       # hash_off, hash_sz, sig_off, sig_sz
        0, 0, 0, 0,       # pk_off, pk_sz, pk_meta_off, pk_meta_sz
        0, len(desc),     # descriptors_offset, descriptors_size
        0,                # rollback_index
        0,                # flags
        0,                # rollback_index_location
        release,
        b"\x00" * 80,     # reserved
    )
    assert len(hdr) == AVB_VBMETA_HEADER_SIZE
    return hdr + aux


def append_avb_footer(image_bytes: bytes, partition_size: int = 0,
                      partition_name: str = "boot") -> bytes:
    orig_size = len(image_bytes)
    vbmeta = build_vbmeta_blob(image_bytes, partition_name=partition_name)
    vbmeta_offset = align_up(orig_size, PAGE_SIZE)
    min_total = align_up(vbmeta_offset + len(vbmeta) + AVB_FOOTER_SIZE, PAGE_SIZE)

    if partition_size == 0:
        total_size = min_total
    else:
        if partition_size < min_total or (partition_size % PAGE_SIZE) != 0:
            raise ValueError(f"partition_size {partition_size} invalid (min {min_total})")
        total_size = partition_size

    footer = struct.pack(
        ">4sIIQQQ28s",
        AVB_FOOTER_MAGIC,
        1, 0,             # footer version 1.0
        orig_size,
        vbmeta_offset,
        len(vbmeta),
        b"\x00" * 28,
    )
    assert len(footer) == AVB_FOOTER_SIZE

    out = bytearray(total_size)
    out[:orig_size] = image_bytes
    out[vbmeta_offset : vbmeta_offset + len(vbmeta)] = vbmeta
    out[total_size - AVB_FOOTER_SIZE :] = footer
    return bytes(out)


def main() -> int:
    ap = argparse.ArgumentParser(description="Append AVB 2.0 vbmeta + AVBf v1.0 footer")
    ap.add_argument("--in", dest="in_path", required=True, help="Input boot v4 image")
    ap.add_argument("--out", required=True, help="Output AVB-footed boot image")
    ap.add_argument("--partition-size", type=int, default=0,
                    help="Target partition size in bytes (0 = compact 4K-aligned; 67108864 for 64 MiB boot_a)")
    ap.add_argument("--partition-name", default="boot", help="AVB hash descriptor partition name")
    args = ap.parse_args()

    with open(args.in_path, "rb") as f:
        raw = f.read()

    out = append_avb_footer(raw, partition_size=args.partition_size,
                            partition_name=args.partition_name)
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "wb") as f:
        f.write(out)

    digest = hashlib.sha256(out).hexdigest()
    print(f"AVB-footed image: {args.out} ({len(out)} bytes, sha256={digest})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
