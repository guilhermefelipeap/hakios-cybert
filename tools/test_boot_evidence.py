import unittest
from check_boot_evidence import review

LOG = """product: cybert
current-slot: a
securestate: flashing_unlocked
is-userspace: no
"""


class EvidenceTests(unittest.TestCase):
    def test_consistent_is_not_write_permission(self):
        r = review(LOG, '_a', 'A171VVH.36-27')
        self.assertEqual(r['issues'], [])
        self.assertFalse(r['write_authorized'])
        self.assertFalse(r['installed_partition_hashes_verified'])

    def test_changed_slot(self):
        self.assertTrue(review(LOG, '_b', 'A171VVH.36-27')['issues'])

    def test_conflicting_logs(self):
        self.assertTrue(review(LOG + 'current-slot: b\n', '_a', 'A171VVH.36-27')['issues'])

    def test_missing_data(self):
        self.assertTrue(review('', '', '')['issues'])

    def test_bootloader_prefix(self):
        prefixed = ''.join('(bootloader) ' + line + '\n' for line in LOG.splitlines())
        self.assertEqual(review(prefixed, '_a', 'A171VVH.36-27')['issues'], [])


if __name__ == '__main__':
    unittest.main()
