#!/usr/bin/env python3
"""Host unit tests for pack_boot_v4.py and avb_footer.py."""

import hashlib
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
import pack_boot_v4
import avb_footer


def test_pack_and_avb() -> None:
    fake_kernel = b"\x1f\x8b\x08\x00" + (b"CYBERT" * 512)
    boot_img = pack_boot_v4.build_boot_v4(fake_kernel)
    assert boot_img[:8] == b"ANDROID!"
    ksize, rsize, _osv, hdr_sz = struct.unpack_from("<4I", boot_img, 8)
    hdr_ver, = struct.unpack_from("<I", boot_img, 40)
    assert ksize == len(fake_kernel)
    assert rsize == 0
    assert hdr_sz == 1584
    assert hdr_ver == 4
    assert len(boot_img) % 4096 == 0

    # Compact AVB footer
    footed = avb_footer.append_avb_footer(boot_img)
    assert len(footed) % 4096 == 0
    footer = footed[-64:]
    magic, maj, minv, orig_sz, vb_off, vb_sz = struct.unpack_from(">4sIIQQQ", footer, 0)
    assert magic == b"AVBf"
    assert (maj, minv) == (1, 0)
    assert orig_sz == len(boot_img)
    assert vb_off % 4096 == 0
    assert footed[vb_off : vb_off + 4] == b"AVB0"
    assert vb_off + vb_sz <= len(footed) - 64

    # Verify SHA-256 hash descriptor inside vbmeta matches boot_img
    expected_digest = hashlib.sha256(boot_img).digest()
    vb_blob = footed[vb_off : vb_off + vb_sz]
    assert expected_digest in vb_blob

    # Fixed 64 KiB partition-size check
    fixed = avb_footer.append_avb_footer(boot_img, partition_size=65536)
    assert len(fixed) == 65536
    assert fixed[-64:-60] == b"AVBf"

    print("pack_boot_v4 + avb_footer tests OK")


if __name__ == "__main__":
    test_pack_and_avb()
