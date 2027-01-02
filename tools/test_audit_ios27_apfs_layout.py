import tempfile
import unittest
import struct
from pathlib import Path

from audit_ios27_apfs_layout import audit_image, classify, detect_image_format


def vol(name, role, sealed=False):
    return {'name': name, 'role': role, 'sealed_flag': sealed}


class APFSLayoutTests(unittest.TestCase):
    def test_names_do_not_assign_roles(self):
        result = classify([vol('System', 0), vol('Data', 0), vol('Preboot', 0)], 3, 7, 0)
        self.assertTrue(result['metadata_inventory_complete'])
        self.assertFalse(any(result['required_role_presence'].values()))
        self.assertFalse(result['role_topology_candidate'])

    def test_correct_roles_not_trust(self):
        result = classify([vol('S', 1, True), vol('P', 16), vol('D', 64)], 3, 7, 0)
        self.assertTrue(result['role_topology_candidate'])
        self.assertTrue(result['system_sealed_flag_present'])
        self.assertFalse(result['system_seal_verified'])
        self.assertFalse(result['device_installation_ready'])

    def test_partial_or_bad_inventory(self):
        volumes = [vol('S', 1), vol('P', 16), vol('D', 64)]
        for expected, checksums, bad in [(4, 7, 0), (3, 0, 0), (3, 7, 1)]:
            self.assertFalse(classify(volumes, expected, checksums, bad)['role_topology_candidate'])

    def test_fake_image_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'not-apfs.bin'
            path.write_bytes(bytes(4096))
            with self.assertRaises(ValueError):
                audit_image(path)

    def test_raw_image_with_dmg_extension(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'image.dmg'
            blob = bytearray(4096)
            struct.pack_into('<4sIQ', blob, 32, b'NXSB', 4096, 1)
            path.write_bytes(blob)
            self.assertEqual(detect_image_format(path), 'raw-apfs')
            struct.pack_into('<Q', blob, 40, 2)
            path.write_bytes(blob)
            with self.assertRaises(ValueError):
                detect_image_format(path)

    def test_udif_candidate_and_unknown(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp)/'image.bin'
            path.write_bytes(bytes(4096)+b'koly'+bytes(508))
            self.assertEqual(detect_image_format(path), 'udif-candidate')
            path.write_bytes(bytes(4096))
            with self.assertRaises(ValueError):
                detect_image_format(path)


if __name__ == '__main__':
    unittest.main()
