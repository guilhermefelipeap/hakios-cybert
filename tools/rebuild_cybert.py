"""Rebuild Cybert's embedded diagnostic XNUP off-device. No flash or boot."""
from pathlib import Path
import gzip
import importlib.util
import re
import struct
import subprocess
import sys
import tempfile

from cybert_ios27 import BASE, BOOT, check_root, constant

BUILD = BASE / 'hakios-cybert/loader/mt6897/build'
READER = BASE / 'upstream/hakios-xnu-kernel/tools/apfs/apfs.py'


def unpack(stage):
    match = re.search(rb'XNUP.{4}kernel\x00{10}', stage, re.S)
    if not match:
        raise ValueError('Missing XNUP kernel entry')
    start = match.start()
    magic, length = struct.unpack_from('<4sI', stage, start)
    end = start + 8 + length
    if magic != b'XNUP' or end > len(stage) or length + 8 > constant('PAYLOAD_MAX_SIZE'):
        raise ValueError('Invalid embedded XNUP')
    pos = start + 8
    parts = {}
    for name in (b'kernel', b'ramdisk', b'cmdline'):
        key, size, reserved = struct.unpack_from('<16sII', stage, pos)
        pos += 24
        if key != name.ljust(16, b'\0') or reserved or not size or pos + size > end:
            raise ValueError('Unexpected embedded layout')
        parts[name] = stage[pos:pos+size]
        pos += (size + 15) & ~15
    if stage[pos:end] != bytes(24):
        raise ValueError('Unexpected XNUP terminator')
    return stage[start:end], parts


def rebuild():
    stage = (BUILD / 'stage1.Image').read_bytes()
    boot = (BUILD / 'boot_xnu_cybert.img').read_bytes()
    n = struct.unpack_from('<I', boot, 8)[0]
    if boot[:8] != b'ANDROID!' or gzip.decompress(boot[4096:4096+n]) != stage:
        raise ValueError('Android image and stage1 disagree')
    original, parts = unpack(stage)
    kernel = parts[b'kernel']
    if kernel[:8] != struct.pack('<II', 0xfeedfacf, 0x100000c) or b'Darwin Kernel Version 12377.121.6:' not in kernel:
        raise ValueError('Unexpected Cybert kernel')
    cmd = parts[b'cmdline'].removesuffix(b'\0').decode('ascii')
    if 'rd=md0' not in cmd.split() or 'vm_compression_limit' in cmd or b'vm_compression_limit' not in kernel:
        raise ValueError('Unexpected boot arguments or missing compressor option')
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        k, root, out = work/'kernel.bin', work/'root.apfs', work/'payload.bin'
        k.write_bytes(kernel)
        root.write_bytes(parts[b'ramdisk'])
        check_root(root, 12288)
        run = [sys.executable, '-B']
        spec = importlib.util.spec_from_file_location('cybert_apfs', READER)
        reader = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(reader)
        # Windows lacks os.pread. Use the already loaded 4 MiB raw image.
        class MemoryImage:
            size = len(parts[b'ramdisk'])
            def __init__(self, path):
                self.path = path
            def read(self, off, length):
                return parts[b'ramdisk'][off:off+length]
            def close(self):
                pass
        reader.RawImage = MemoryImage
        if reader.main(['apfs.py', 'tree', str(root)]):
            raise ValueError('Cannot read APFS tree')
        pack = run + [str(BOOT/'mkpayload.py'), '-o', str(out), 'kernel='+str(k),
                      'ramdisk='+str(root), '--cmdline']
        subprocess.run(pack + [cmd], check=True)
        if out.read_bytes() != original:
            raise ValueError('Baseline XNUP did not reproduce exactly')
        subprocess.run(pack + [cmd + ' vm_compression_limit=131072'], check=True)
        candidate = out.read_bytes()
        _, parsed = unpack(candidate)
        if parsed[b'kernel'] != kernel or parsed[b'ramdisk'] != parts[b'ramdisk']:
            raise ValueError('Embedded binaries changed')
        dest = BUILD / 'ios27-offline'
        dest.mkdir(exist_ok=True)
        for path in (k, root, out):
            target = dest / path.name
            if target.exists() and target.read_bytes() == path.read_bytes():
                continue
            with target.open('xb') as f:
                f.write(path.read_bytes())
        print('Baseline byte-identical. Diagnostic candidate:', parsed[b'cmdline'])


if __name__ == '__main__':
    rebuild()
