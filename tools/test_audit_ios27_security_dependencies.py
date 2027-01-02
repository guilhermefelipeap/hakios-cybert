import plistlib
import struct
import unittest

from audit_ios27_security_dependencies import dependencies
from test_audit_ios27_kernel_abi import macho


def fixture(payload, offset=184):
    segment = struct.pack('<II16sQQQQiiII', 0x19, 152, b'__PRELINK_INFO',
                          0, len(payload), offset, len(payload), 1, 1, 1, 0)
    section = struct.pack('<16s16sQQIIIIIIII', b'__info', b'__PRELINK_INFO',
                          0, len(payload), offset, 0, 0, 0, 0, 0, 0, 0)
    return macho([segment + section], 2, 12, payload)


class SecurityDependenciesTests(unittest.TestCase):
    def test_declared_dependencies(self):
        records = [{ 'CFBundleIdentifier': 'com.apple.driver.AppleMobileFileIntegrity',
                    'CFBundleVersion': '1.0', 'OSBundleLibraries': {'com.apple.security.AppleImage4': '1.0'}},
                   {'CFBundleIdentifier': 'com.apple.security.AppleImage4', 'CFBundleVersion': '7.0'}]
        for fmt in (plistlib.FMT_XML, plistlib.FMT_BINARY):
            result = dependencies(fixture(plistlib.dumps({'_PrelinkInfoDictionary': records}, fmt=fmt)))
            self.assertEqual(result['status'], 'parsed')
            self.assertEqual(result['bundle_records'], 2)
            entry = result['security_records'][0]['declared_dependencies'][0]
            self.assertTrue(entry['stock_metadata_record_present'])
            self.assertEqual(entry['stock_declared_version'], '7.0')

    def test_missing_and_unrecognized(self):
        self.assertEqual(dependencies(macho())['status'], 'metadata_section_absent')
        self.assertEqual(dependencies(fixture(b'unknown'))['status'], 'unrecognized_metadata_encoding')

    def test_invalid_bounds(self):
        result = dependencies(fixture(b'unknown', 10000))
        self.assertEqual(result['status'], 'invalid_or_unsupported_section_bounds')
        self.assertEqual(result['security_records'], [])
        self.assertIn('offset=10000', result['diagnostic'])

    def test_empty_section(self):
        self.assertEqual(dependencies(fixture(b'', 0))['status'],
                         'metadata_section_empty_or_not_file_backed')

    def test_nonempty_section_at_header_rejected(self):
        self.assertEqual(dependencies(fixture(b'unknown', 0))['status'],
                         'invalid_or_unsupported_section_bounds')


if __name__ == '__main__':
    unittest.main()
