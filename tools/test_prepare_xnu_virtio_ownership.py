import tempfile
import unittest
from pathlib import Path
from prepare_xnu_virtio_ownership import PROJECT, TARGET, stage, transform


class OwnershipTests(unittest.TestCase):
    def test_stage(self):
        original = PROJECT.parent / 'upstream/hakios-xnu-kernel/drivers/board/virtio_blk.c'
        source = original.read_text(encoding='utf-8')
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            (root / 'osfmk').mkdir()
            path = root / TARGET
            path.parent.mkdir(parents=True)
            path.write_text(source, encoding='utf-8')
            report = stage(root)
            self.assertNotEqual(report['before_sha256'], report['after_sha256'])
            staged = path.read_text(encoding='utf-8')
            self.assertIn('vm_offset_t va = d->dma_bounce;', staged)
            self.assertIn('memcpy(data, (const void *)va, len);', staged)
            self.assertIn('cybert_virtio_quarantine(&d->dma_owner);', staged)
            self.assertNotIn('kmem_free(kernel_map, d->dma_bounce', staged)
            self.assertIn('kmem_free(kernel_map, bounce, BLK_MAX_XFER);', staged)
            with self.assertRaises(ValueError):
                stage(root)
            self.assertEqual(path.read_text(encoding='utf-8'), staged)
        self.assertEqual(original.read_text(encoding='utf-8'), source)

    def test_unknown_source(self):
        with self.assertRaises(ValueError):
            transform('not a driver')


if __name__ == '__main__':
    unittest.main()
