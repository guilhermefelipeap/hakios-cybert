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


if __name__ == '__main__':
    unittest.main()
