import struct
import unittest

from audit_ios27_userland_abi import inspect_userland, correlate_sample, command_string
from qemu_readonly_apfs_probe import fnv1a


def string_command(cmd, text, minimum):
    payload = text.encode() + b"\0"
    length = (minimum + len(payload) + 7) & ~7
    return (struct.pack("<III", cmd, length, minimum)
            + bytes(minimum - 12) + payload + bytes(length - minimum - len(payload)))


def image(*commands, kind=2):
    body = b"".join(commands)
    return struct.pack("<8I", 0xFEEDFACF, 0x0100000C, 0x80000002, kind,
                       len(commands), len(body), 0, 0) + body


class AuditTests(unittest.TestCase):
    def test_load_metadata(self):
        data = image(string_command(0xE, "/usr/lib/dyld", 12),
                     string_command(0xC, "/usr/lib/libFixture.dylib", 24),
                     struct.pack("<6I", 0x32, 24, 2, 0x1B0200, 0x1B0200, 0))
        result = inspect_userland(data)
        self.assertEqual(result["architecture"], "ARM64e")
        self.assertEqual(result["dylinker"][0]["path"], "/usr/lib/dyld")
        self.assertEqual(result["dependencies"][0]["path"], "/usr/lib/libFixture.dylib")
        self.assertEqual(result["build_versions"][0]["minimum_os"], "27.2.0")

    def test_dyld_type_and_bad_signature(self):
        self.assertEqual(inspect_userland(image(kind=7))["file_type"], "MH_DYLINKER")
        with self.assertRaises(ValueError):
            inspect_userland(image(struct.pack("<4I", 0x1D, 16, 999, 10)))

    def test_bad_string(self):
        with self.assertRaises(ValueError):
            command_string(struct.pack("<III", 0xE, 16, 999) + bytes(4), 0, 16, 12)

    def test_evidence_correlation(self):
        data = b"fixture"
        row = {"matches": True, "expected_bytes": len(data), "guest_bytes": len(data),
               "expected_fnv1a": fnv1a(data), "guest_fnv1a": fnv1a(data)}
        self.assertTrue(correlate_sample(data, row))
        self.assertFalse(correlate_sample(b"different", row))
        self.assertFalse(correlate_sample(data, {**row, "matches": False}))


if __name__ == "__main__":
    unittest.main()
