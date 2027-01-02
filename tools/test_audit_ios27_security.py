"""Host-only audit regressions with synthetic artifacts."""
import tempfile
import struct
import unittest
import zipfile
from pathlib import Path
from audit_ios27_security import CACHE_ARTIFACTS, compare_files, ipsw_inventory, signature_envelope


class AuditTests(unittest.TestCase):
    def test_code_signing_header_is_only_a_hint(self):
        data = struct.pack('>II', 0xFADE0CC1, 12) + bytes(4)
        result = signature_envelope(data)
        self.assertEqual(result['code_signing_blob']['kind'], 'detached signature')
        self.assertTrue(result['code_signing_blob']['length_matches_file'])
        self.assertFalse(result['signature_verified'])
        self.assertTrue(signature_envelope(b'bplist00')['binary_plist_header'])
    def test_der_structure_not_verified(self):
        oid = bytes.fromhex('06092a864886f70d010702')
        info = signature_envelope(bytes([0x30, len(oid)])+oid)
        self.assertTrue(info['der_sequence_size_matches'])
        self.assertTrue(info['cms_signed_data_oid_present'])
        self.assertFalse(info['signature_verified'])
        self.assertFalse(signature_envelope(b'\x30\x80')['der_sequence_size_matches'])

    def test_comparison_rejects_missing_or_changed_bytes(self):
        with tempfile.TemporaryDirectory() as temp:
            root, image = Path(temp)/'root', Path(temp)/'image'
            for rel in CACHE_ARTIFACTS:
                for base in (root, image):
                    p = base/rel
                    p.parent.mkdir(parents=True, exist_ok=True)
                    p.write_bytes(b'original fixture')
            self.assertTrue(all(i['byte_identical'] for i in compare_files(root, image)))
            (image/CACHE_ARTIFACTS[0]).write_bytes(b'changed fixture')
            (image/CACHE_ARTIFACTS[1]).unlink()
            records = compare_files(root, image)
            self.assertFalse(records[0]['byte_identical'])
            self.assertFalse(records[1]['byte_identical'])
            self.assertTrue(records[2]['byte_identical'])

    def test_zip_inventory_does_not_extract(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'fixture.ipsw'
            with zipfile.ZipFile(path, 'w') as z:
                z.writestr('Firmware/root.dmg.trustcache', b'fixture')
                z.writestr('kernelcache.release.fixture', b'fixture')
                z.writestr('unrelated.dmg', b'fixture')
            self.assertEqual(len(ipsw_inventory(path)), 2)
            self.assertEqual(list(Path(temp).iterdir()), [path])


if __name__ == '__main__':
    unittest.main()
