import unittest
from audit_cybert_display_irqs import compare, parse_snapshot, drm_snapshot


def fixture(counts='5 3', irq=405, label='14402000.disp-ovl0'):
    return f' CPU0 CPU1\n {irq}: {counts} GICv3 419 Level {label}\n 506: 1 2 GICv3 620 Level OTHER\n'


class Tests(unittest.TestCase):
    def test_delta(self):
        records = {r['intid']: r for r in compare(fixture(), fixture('8 4'))['interrupts']}
        self.assertEqual(records[419]['counter_delta'], 4)
        self.assertEqual(records[419]['linux_irq'], 405)
        self.assertFalse(records[620]['handler_matches'])
        self.assertIsNone(records[620]['counter_total'])
        self.assertIsNone(records[444]['linux_irq'])

    def test_unstable(self):
        for after in (fixture('4 7'), fixture(irq=406), fixture(label='WRONG')):
            row = next(r for r in compare(fixture(), after)['interrupts'] if r['intid'] == 419)
            self.assertIsNone(row['counter_delta'])

    def test_missing_header(self):
        with self.assertRaises(ValueError):
            parse_snapshot('Permission denied')

    def test_drm_bindings(self):
        def read(cmd, path):
            if cmd == 'readlink':
                return '../1e802000.iommu/iommu/mtk-iommu.0x000000001e802000'
            return {'status': 'connected', 'enabled': 'enabled', 'dpms': 'Off',
                    'modes': '1220x2712\n1220x2712'}[path.split('/')[-1]]
        state = drm_snapshot(read)
        self.assertTrue(state['all_display_bindings_observed'])
        self.assertEqual(len(state['display_iommu_binding_matches']), 9)
        self.assertEqual(state['listed_modes'], ['1220x2712'])
        self.assertEqual(state['dpms'], 'Off')
        self.assertFalse(drm_snapshot(lambda *args: None)['all_display_bindings_observed'])
        self.assertFalse(drm_snapshot(lambda *args: 'unrelated')['all_display_bindings_observed'])


if __name__ == '__main__':
    unittest.main()
