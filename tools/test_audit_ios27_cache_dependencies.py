import struct
import tempfile
import unittest
from pathlib import Path

from audit_ios27_cache_dependencies import image_index, image_identity, mapped_identity


def fixture_index(modern=True):
    data = bytearray(1024)
    data[:16] = b"dyld_v1  arm64e "
    struct.pack_into("<I", data, 16, 0x200 if modern else 0x80)
    struct.pack_into("<II", data, 0x1c0 if modern else 0x18, 0x240, 1)
    struct.pack_into("<QQQII", data, 0x240, 0x180000000, 0, 0, 0x280, 0)
    name = b"/usr/lib/libFixture.dylib\0"
    data[0x280:0x280+len(name)] = name
    return data


def fixture_dylib():
    name = b"/usr/lib/libFixture.dylib\0"
    length = (24+len(name)+7) & ~7
    command = (struct.pack("<6I", 0xd, length, 24, 0, 0x20000, 0x10000)
               + name + bytes(length-24-len(name)))
    return struct.pack("<8I", 0xfeedfacf, 0x0100000c, 2, 6, 1, length, 0, 0) + command


class DependencyTests(unittest.TestCase):
    def test_old_and_new_index(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory)/"cache"
            for modern in (False, True):
                p.write_bytes(fixture_index(modern))
                self.assertEqual(image_index(p), {"/usr/lib/libFixture.dylib": 0x180000000})

    def test_bad_index(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory)/"cache"
            data = fixture_index()
            struct.pack_into("<I", data, 0x240+24, 4096)
            p.write_bytes(data)
            with self.assertRaises(ValueError):
                image_index(p)

    def test_identity(self):
        blob = fixture_dylib()
        self.assertEqual(image_identity(blob)["current_version"], "2.0.0")
        self.assertEqual(image_identity(blob)["architecture"], "ARM64e")
        with self.assertRaises(ValueError):
            image_identity(blob[:-1])

    def test_mapping(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory)/"cache.01"
            p.write_bytes(bytes(16)+fixture_dylib())
            region = (p, 0x180000000, len(fixture_dylib()), 16)
            self.assertEqual(mapped_identity(0x180000000, [region])["install_name"],
                             "/usr/lib/libFixture.dylib")
            with self.assertRaises(ValueError):
                mapped_identity(0x180000000, [region, region])


if __name__ == "__main__":
    unittest.main()
