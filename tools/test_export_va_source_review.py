import json
from pathlib import Path
import tempfile
import unittest

from export_va_source_review import REQUIRED, export, digest


class ExportTests(unittest.TestCase):
    def test_only_selected_sources_and_reference_hash(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            root, parent = base/'xnu', base/'project'
            parent.mkdir()
            for rel in REQUIRED:
                path = root/rel
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text('/* fixture */\n')
            kernel = root/'BUILD/obj/mach.development.bcm2837'
            kernel.parent.mkdir(parents=True)
            kernel.write_bytes(b'reference fixture')
            (root/'osfmk/arm/pmap/image.bin').write_bytes(b'not source')
            out, count, _, sha = export(root, parent)
            self.assertEqual(count, len(REQUIRED))
            self.assertEqual(sha, digest(kernel))
            manifest = json.loads((out/'source-review.json').read_text())
            self.assertEqual(manifest['reference_kernel_sha256'], sha)
            self.assertEqual({r['path'] for r in manifest['files']}, set(REQUIRED))
            self.assertFalse((out/'BUILD/obj/mach.development.bcm2837').exists())
            self.assertFalse((out/'osfmk/arm/pmap/image.bin').exists())

    def test_missing_source_does_not_create_destination(self):
        with tempfile.TemporaryDirectory() as d:
            base = Path(d)
            root, parent = base/'xnu', base/'project'
            root.mkdir()
            parent.mkdir()
            with self.assertRaises(ValueError):
                export(root, parent)
            self.assertEqual(list(parent.iterdir()), [])
