import tempfile
import unittest
from pathlib import Path
from prepare_xnu_dma_alloc_probe import stage, assess, TARGET, TREE_TARGET, ANCHOR, CALL


class ProbeTests(unittest.TestCase):
    def test_stage_copy(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            path = root / TARGET
            path.parent.mkdir(parents=True)
            path.write_text(ANCHOR + 'void other() {\n' + CALL + '}\n')
            result = stage(root)
            self.assertNotEqual(result['before_sha256'], result['after_sha256'])
            source = path.read_text()
            self.assertIn('strcmp(board->name, "qemu-virt")', source)
            self.assertIn('\tcybert_dma_alloc_probe();\n' + CALL, source)
            with self.assertRaises(ValueError):
                stage(root)
            self.assertEqual(path.read_text(), source)

    def test_marker(self):
        page = 16384
        pages = (4992 * 2712 + page - 1) // page
        serial = f'CYBERT DMA ALLOC OK buffers=2 page={page} pages_each={pages} bytes_each={pages * page} unmapped=1'
        self.assertFalse(assess(serial)['device_mapping_verified'])
        segment = f'CYBERT DMA SEGMENTS OK front=17 back=23 pages_each={pages} unmapped=1'
        self.assertTrue(assess(serial + '\n' + segment, True)['unmapped_segments_match'])
        for suffix in ('', '\n' + segment + '\n' + segment, '\n' + segment.replace('front=17', 'front=0')):
            with self.assertRaises(ValueError):
                assess(serial + suffix, True)
        for bad in ('', serial + '\n' + serial, serial + '\nCYBERT DMA ALLOC FAIL', serial.replace('unmapped=1', 'unmapped=0')):
            with self.assertRaises(ValueError):
                assess(bad)

    def test_subpages(self):
        alloc = 'CYBERT DMA ALLOC OK buffers=2 page=16384 pages_each=827 bytes_each=13549568 unmapped=1'
        segment = 'CYBERT DMA SEGMENTS OK front=33 back=34 pages_each=827 unmapped=1'
        sub = 'CYBERT DMA SUBPAGES OK unit=4096 units_each=3308 cpu_rw=1 unmapped=1'
        base = alloc + '\n' + segment + '\n'
        result = assess(base + sub, require_subpages=True)
        self.assertTrue(result['physical_subpages_match'])
        self.assertEqual(result['subpages_each'], 3308)
        self.assertFalse(result['device_mapping_verified'])
        self.assertNotIn('physical_subpages_match', assess(base))
        for bad in (base, alloc + '\n' + sub, base + sub + '\n' + sub,
                    base + sub.replace('3308', '827'), base + sub.replace('cpu_rw=1', 'cpu_rw=0'),
                    base + sub.replace('unmapped=1', 'unmapped=0')):
            with self.assertRaises(ValueError):
                assess(bad, require_subpages=True)

    def test_assembled_tree_only(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree, overlay = root / TREE_TARGET, root / TARGET
            source = ANCHOR + 'void other() {\n' + CALL + '}\n'
            for path in (tree, overlay):
                path.parent.mkdir(parents=True)
                path.write_text(source)
            result = stage(root, TREE_TARGET)
            self.assertEqual(result['target'], TREE_TARGET.as_posix())
            self.assertIn('cybert_dma_alloc_probe();', tree.read_text())
            self.assertEqual(source, overlay.read_text())

    def test_iomapper(self):
        alloc = 'CYBERT DMA ALLOC OK buffers=2 page=16384 pages_each=827 bytes_each=13549568 unmapped=1'
        seg = 'CYBERT DMA SEGMENTS OK front=33 back=34 pages_each=827 unmapped=1'
        sub = 'CYBERT DMA SUBPAGES OK unit=4096 units_each=3308 cpu_rw=1 unmapped=1'
        marker = 'CYBERT IOMAPPER OK maps=2 unmaps=2 unit=4096 units_each=3308 nonidentity=1 invalidated=1 global_unchanged=1 device=0'
        base = '\n'.join((alloc, seg, sub)) + '\n'
        result = assess(base + marker, require_iomapper=True)
        self.assertTrue(result['software_iomapper_reported'])
        self.assertFalse(result['device_mapping_verified'])
        for bad in ('', marker + '\n' + marker, marker.replace('device=0', 'device=1'), marker.replace('unmaps=2', 'unmaps=1'), marker.replace('3308', '827'), marker + '\nCYBERT IOMAPPER FAIL'):
            with self.assertRaises(ValueError):
                assess(base + bad, require_iomapper=True)
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            tree = root / TREE_TARGET
            tree.parent.mkdir(parents=True)
            tree.write_text(ANCHOR + 'void other() {\n' + CALL + '}\n')
            result = stage(root, TREE_TARGET, iomapper=True)
            self.assertTrue(result['iomapper_probe'])
            self.assertIn('class CybertDiagnosticIOMapper', tree.read_text())


if __name__ == '__main__':
    unittest.main()
