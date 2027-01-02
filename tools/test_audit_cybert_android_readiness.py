import unittest

from audit_cybert_android_readiness import cpu_inventory, memory_inventory, selected_device


class AndroidReadinessTests(unittest.TestCase):
    def test_pac_common_features(self):
        report = cpu_inventory('processor : 0\nFeatures : fp paca pacg\nprocessor : 1\nFeatures : fp paca\n')
        self.assertEqual(report['cpu_records'], 2)
        self.assertTrue(report['address_pac_reported'])
        self.assertFalse(report['generic_pac_reported'])
        self.assertFalse(report['runtime_va43_verified'])

    def test_unknown_features(self):
        self.assertIsNone(cpu_inventory('processor : 0')['address_pac_reported'])

    def test_memory_not_contiguous(self):
        self.assertEqual(memory_inventory('MemTotal: 12345 kB')['android_memtotal_kib'], 12345)
        self.assertFalse(memory_inventory('MemTotal: 12345 kB')['contiguous_ram_window_measured'])

    def test_refuse_wrong_device_state(self):
        for output in ('List of devices attached\n', 'a unauthorized\n', 'a device\nb device\n'):
            with self.assertRaises(ValueError):
                selected_device(output)
        self.assertEqual(selected_device('List of devices attached\nfixture device\n'), 'fixture')


if __name__ == '__main__':
    unittest.main()
