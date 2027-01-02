import struct
import unittest

from audit_ios27_kernel_abi import compare, inspect, macho_metadata


def macho(commands=(), subtype=0, filetype=2, tail=b''):
    commands = b''.join(commands)
    at = count = 0
    while at < len(commands):
        at += struct.unpack_from('<I', commands, at+4)[0]
        count += 1
    return struct.pack('<8I', 0xFEEDFACF, 0x0100000C, subtype, filetype,
                       count, len(commands), 0, 0)+commands+tail


def build_version(platform=2, version=0x1b0200):
    return struct.pack('<6I', 0x32, 24, platform, version, version, 0)


def fileset(name, offset):
    text = name.encode()+b'\0'
    text += bytes((-len(text)) % 8)
    return struct.pack('<IIQQII', 0x80000035, 32+len(text), 0, offset, 32, 0)+text


class KernelABITests(unittest.TestCase):
    def test_kernel_build_and_architecture(self):
        data = macho([build_version()], 2, tail=b'Darwin Kernel Version 27.2.0: fixture\0')
        result = inspect(data)
        self.assertEqual(result['architecture'], 'ARM64e')
        self.assertEqual(result['build_versions'][0]['minimum_os'], '27.2.0')
        self.assertEqual(result['embedded_darwin_version_strings'], ['Darwin Kernel Version 27.2.0: fixture'])

    def test_fileset_child_metadata(self):
        name = 'com.apple.driver.AppleMobileFileIntegrity'
        child = macho([build_version()], 2, 11)
        cmd = fileset(name, 32+len(fileset(name, 0)))
        stock = macho([cmd], 2, 12, child)
        result = compare(stock, macho())
        self.assertEqual(result['stock']['fileset_entry_count'], 1)
        self.assertEqual(result['stock']['selected_fileset_entries'][0]['name'], name)
        self.assertFalse(result['same_container_type'])
        self.assertFalse(result['abi_compatibility_verified'])
        self.assertFalse(result['security_compatibility_verified'])

    def test_invalid_fileset_and_command_bounds(self):
        bad_fileset = macho([fileset('com.apple.kernel', 999999)], 2, 12)
        truncated = macho([build_version()])[:-1]
        invalid_magic = bytes(32)
        for data in (bad_fileset, truncated, invalid_magic):
            with self.assertRaises(ValueError):
                macho_metadata(data)

    def test_duplicate_fileset(self):
        entry = fileset('com.apple.kernel', 128)
        offset = 32+2*len(entry)
        entry = fileset('com.apple.kernel', offset)
        with self.assertRaises(ValueError):
            macho_metadata(macho([entry, entry], 2, 12, macho()))


if __name__ == '__main__':
    unittest.main()
