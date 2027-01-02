#!/usr/bin/env python3
import hashlib
import struct
import tempfile
import unittest
from pathlib import Path

import mk_synthetic_dma_image as mod


class TestSyntheticDmaImage(unittest.TestCase):
    def test_deterministic_and_unique_subpages(self):
        a = mod.generate_bytes(64 * 1024, seed=mod.DEFAULT_SEED)
        b = mod.generate_bytes(64 * 1024, seed=mod.DEFAULT_SEED)
        self.assertEqual(a, b)
        pages = [a[i : i + 4096] for i in range(0, len(a), 4096)]
        self.assertEqual(len(set(pages)), 16)
        self.assertEqual(struct.unpack_from("<Q", a, 0)[0], mod.expected_word(0))
        self.assertEqual(struct.unpack_from("<Q", a, 4096)[0], mod.expected_word(4096))

    def test_write_image_matches_stream_sha256(self):
        with tempfile.TemporaryDirectory() as td:
            out = Path(td) / "syn.img"
            meta = mod.write_image(out, size=128 * 1024, seed=0x123456789ABCDEF0)
            data = out.read_bytes()
            self.assertEqual(len(data), 128 * 1024)
            self.assertEqual(meta["sha256"], hashlib.sha256(data).hexdigest())
            self.assertEqual(meta["subpages_4k"], 32)
            self.assertEqual(meta["pages_16k"], 8)

    def test_rejects_unaligned_size(self):
        with self.assertRaises(ValueError):
            mod.generate_bytes(5000)


if __name__ == "__main__":
    unittest.main()
