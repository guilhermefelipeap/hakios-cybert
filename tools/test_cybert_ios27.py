import struct
import subprocess
import sys
import unittest
from tempfile import TemporaryDirectory
from pathlib import Path
import cybert_ios27 as port


class ResidentTests(unittest.TestCase):
    def setUp(self):
        tmp = TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        folder = Path(tmp.name)
        self.kernel = folder / 'kernel'
        self.kernel.write_bytes(struct.pack('<II', 0xfeedfacf, 0x100000c))
        self.root = folder / 'root.apfs'
        self.out = folder / 'payload.bin'
        image = bytearray(4096)
        struct.pack_into('<4sIQ', image, 32, b'NXSB', 4096, 1)
        self.root.write_bytes(image)

    def build(self, window=2048):
        port.package(self.kernel, self.root, window, self.out)

    def test_payload(self):
        self.build()
        data = self.out.read_bytes()
        pos = 8
        entries = {}
        while pos < len(data)-24:
            name, size, reserved = struct.unpack_from('<16sII', data, pos)
            pos += 24
            entries[name.rstrip(b'\0')] = data[pos:pos+size]
            pos += (size+15) & ~15
        self.assertEqual(data[pos:], bytes(24))
        self.assertEqual(entries, {b'kernel': self.kernel.read_bytes(), b'rdres': b'1000\0',
                         b'cmdline': b'-v rd=md0 vm_compression_limit=131072\0'})

    def test_capacity(self):
        self.assertEqual(port.capacity(12288), 7040 * port.MIB)
        self.assertRaises(ValueError, self.build, 896)
        self.assertRaises(ValueError, self.build, 13312)

    def test_no_overwrite(self):
        self.out.write_bytes(b'keep')
        self.assertRaises(FileExistsError, self.build)
        self.assertEqual(self.out.read_bytes(), b'keep')

    def test_invalid_root(self):
        self.root.write_bytes(b'AEA1')
        self.assertRaises(ValueError, self.build)

    def test_window(self):
        claim = 'platform cybert\nphys window 100000000 size 1f0000000, claim status 0'
        self.assertEqual(port.measured_window(claim), (0x100000000, 7936))
        for bad in (claim + '1', claim + '\n' + claim, '',
                    claim.replace('cybert', 'qemu-virt'),
                    *(claim.replace('100000000', b) for b in
                      ['58000000', 'e0000000', 'f4000000', '100000001', '200000000'])):
            with self.subTest(log=bad):
                self.assertRaises(ValueError, port.measured_window, bad)

    def test_local_apfs(self):
        folder = self.root.parent / 'volume'
        folder.mkdir()
        (folder / 'motd').write_bytes(b'Cybert test volume')
        builder = port.BASE / 'upstream/hakios-xnu-kernel/tools/apfs/mkapfs.py'
        subprocess.run([sys.executable, '-B', str(builder), '-o', str(self.root),
                        'Root=' + str(folder)], check=True)
        self.build()
        self.assertIn(format(self.root.stat().st_size, 'x').encode() + b'\0',
                      self.out.read_bytes())


if __name__ == '__main__':
    unittest.main()
