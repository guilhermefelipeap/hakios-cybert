"""Host tests using synthetic Mach-O headers, not firmware."""
import struct
import plistlib
import tempfile
import unittest
from pathlib import Path
from stage_ios27_boot_task import find_task, stage_task


def executable(extra=b''):
    return struct.pack('<8I', 0xFEEDFACF, 0x100000C, 2, 2, 0, 0, 0, 0)+extra


class TaskTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        base = Path(self.temp.name)
        self.root = base/'rootfs'
        self.work = base/'image-tree'
        (self.root/'sbin').mkdir(parents=True)
        (self.root/'usr/libexec').mkdir(parents=True)
        self.work.mkdir()
        self.launchd = self.root/'sbin/launchd'
        self.launchd.write_bytes(executable(b'/usr/libexec/dirs_cleaner\0'))
        self.source = self.root/'usr/libexec/dirs_cleaner'
        self.source.write_bytes(executable(b'original fixture'))

    def tearDown(self):
        self.temp.cleanup()

    def test_original_bytes(self):
        stage_task(self.root, self.work, 'dirs_cleaner')
        self.assertEqual((self.work/'usr/libexec/dirs_cleaner').read_bytes(), self.source.read_bytes())

    def test_existing_destination_not_overwritten(self):
        stage_task(self.root, self.work, 'dirs_cleaner')
        with self.assertRaisesRegex(ValueError, 'already present'):
            stage_task(self.root, self.work, 'dirs_cleaner')

    def test_missing_path_does_not_invent_alias(self):
        self.source.rename(self.source.with_name('dirscleaner'))
        with self.assertRaisesRegex(ValueError, 'Expected original regular'):
            find_task(self.root, 'dirs_cleaner')

    def test_exact_basename_when_no_path_reference(self):
        self.launchd.write_bytes(executable(b'dirs_cleaner\0'))
        self.source.rename(self.source.with_name('dirscleaner'))
        paths, refs = find_task(self.root, 'dirs_cleaner')
        self.assertEqual(paths, [Path('usr/libexec/dirscleaner')])
        self.assertEqual(refs, [])

    def test_not_executable(self):
        self.source.write_bytes(b'not Mach-O')
        with self.assertRaises(ValueError):
            find_task(self.root, 'dirs_cleaner')

    def cache_fixture(self, signature=True):
        self.launchd.write_bytes(executable(b'/usr/libexec/launchd_cache_loader\0'))
        (self.root/'usr/libexec/launchd_cache_loader').write_bytes(executable(b'cache loader fixture'))
        folder = self.root/'System/Library/xpc'
        folder.mkdir(parents=True)
        cache = folder/'launchd.plist'
        cache.write_bytes(plistlib.dumps({'LaunchDaemons': {'fixture': {'Label': 'fixture'}}}, fmt=plistlib.FMT_BINARY))
        if signature:
            (folder/'launchd.plist.sig').write_bytes(b'original signature fixture')
        return cache

    def test_cache_and_signature_copied_exactly(self):
        cache = self.cache_fixture()
        stage_task(self.root, self.work, 'launchd_cache_loader')
        for p in (cache, cache.with_suffix('.plist.sig')):
            self.assertEqual((self.work/p.relative_to(self.root)).read_bytes(), p.read_bytes())

    def test_no_fabricated_signature(self):
        cache = self.cache_fixture(signature=False)
        stage_task(self.root, self.work, 'launchd_cache_loader')
        self.assertFalse((self.work/cache.relative_to(self.root)).with_suffix('.plist.sig').exists())

    def test_missing_cache_stops_before_copy(self):
        self.cache_fixture().unlink()
        with self.assertRaisesRegex(ValueError, 'job cache not found'):
            stage_task(self.root, self.work, 'launchd_cache_loader')
        self.assertFalse((self.work/'usr/libexec/launchd_cache_loader').exists())


if __name__ == '__main__':
    unittest.main()
