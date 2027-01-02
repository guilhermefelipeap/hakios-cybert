import unittest

from qemu_va_mmu import assess, FRAME


class MmuEvidenceTests(unittest.TestCase):
    def test_exact_success_only(self):
        log = '\n'.join(FRAME)+'\n'
        self.assertTrue(assess(log, 0)['mixed_width_mmu_verified'])
        for bad, code in ((log, 'timeout'), (log, 1), (log*2, 0), ('\n'.join(FRAME[:-1]), 0),
                          (log.replace(FRAME[2], 'CYBERT VA MMU FAILED'), 0)):
            self.assertFalse(assess(bad, code)['mixed_width_mmu_verified'])
