#!/usr/bin/env python3
"""Independent Linux/PCI/EDU SMMUv3 reference, never XNU or phone hardware."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import stat
import subprocess
import tempfile

MAP = 'MAP OK pages=2 unit=4096 nonidentity=1 domain=dma'
TRANSFER = 'TRANSFER OK bytes=4096 operations=2 content_match=1'
UNMAP = 'UNMAP OK pages=2 invalidated=2 freed=2'
CONTROL = 'CONTROL REJECTED reason=no-strict-dma-domain submitted=0'
INIT = 'INIT module_loaded=1'
ROUTE = re.compile(r'ROUTE sid=0x([0-9a-f]+) src_iova=0x([0-9a-f]+) src_pa=0x([0-9a-f]+) dst_iova=0x([0-9a-f]+) dst_pa=0x([0-9a-f]+)$', re.I)
TRACE = re.compile(r'smmuv3_translate_success.*?sid=0x([0-9a-f]+) iova=0x([0-9a-f]+) translated=0x([0-9a-f]+) perm=0x([0-9a-f]+)', re.I)


def assess(serial, trace, status, control=False):
    markers = [line.split('CYBERT SMMU ', 1)[1].strip() for line in serial.splitlines() if 'CYBERT SMMU ' in line]
    fatal = bool(re.search(r'kernel panic|Oops:|BUG:|EDU: clamping DMA|EDU: DMA range', serial + '\n' + trace, re.I))
    events = [tuple(int(v, 16) for v in match.groups()) for match in TRACE.finditer(trace)]
    if control:
        ok = status == 0 and not fatal and markers == [CONTROL, INIT] and not events
        return {'control_rejected_before_dma': ok, 'qemu_exit_status': status, 'trace_events': len(events)}
    route = ROUTE.fullmatch(markers[1]) if len(markers) == 5 else None
    matches = False
    if route and [markers[i] for i in (0, 2, 3, 4)] == [MAP, TRANSFER, UNMAP, INIT]:
        sid, si, sp, di, dp = (int(v, 16) for v in route.groups())
        valid = (si != sp and di != dp and si != di and sp != dp and
                 all(x and x % 4096 == 0 for x in (si, sp, di, dp)) and
                 si < 2**32 and di < 2**32 and sid < 2**16)
        matches = valid and any((s, i, p) == (sid, si, sp) and perm & 1 for s, i, p, perm in events) and any((s, i, p) == (sid, di, dp) and perm & 2 for s, i, p, perm in events)
    ok = status == 0 and not fatal and bool(matches)
    return {'translated_dma_verified': ok, 'trace_matches_guest_route': bool(matches),
            'qemu_exit_status': status, 'trace_events': len(events),
            'device_mapping_verified_in_xnu': False, 'physical_mt6897_verified': False}


def make_initramfs(init, module):
    """Uncompressed newc archive: fixed names and dev/console, no host device access."""
    data = bytearray()
    def entry(name, mode, payload=b'', major=0, minor=0):
        name = name.encode() + b'\0'
        fields = (len(data) + 1, mode, 0, 0, 1, 0, len(payload), 0, 0, major, minor, len(name), 0)
        data.extend(b'070701' + b''.join(f'{x:08x}'.encode() for x in fields))
        data.extend(name)
        data.extend(b'\0' * (-len(data) % 4))
        data.extend(payload)
        data.extend(b'\0' * (-len(data) % 4))
    entry('dev', stat.S_IFDIR | 0o755)
    entry('dev/console', stat.S_IFCHR | 0o600, major=5, minor=1)
    entry('init', stat.S_IFREG | 0o755, init)
    entry('cybert_edu_dma.ko', stat.S_IFREG | 0o644, module)
    entry('TRAILER!!!', 0)
    data.extend(b'\0' * (-len(data) % 512))
    return bytes(data)


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def run(qemu, kernel, ramfs, out, cpus, timeout, control):
    mode = 'none' if control else 'smmuv3'
    trace = out / f'{mode}-trace.log'
    serial = out / f'{mode}-serial.log'
    cmd = [qemu, '-M', f'virt,gic-version=3,iommu={mode},default-bus-bypass-iommu=off',
           '-accel', 'tcg', '-cpu', 'neoverse-n2', '-smp', str(cpus), '-m', '1024M',
           '-nodefaults', '-nic', 'none', '-display', 'none', '-monitor', 'none',
           '-serial', 'stdio', '-no-reboot', '-kernel', str(kernel), '-initrd', str(ramfs),
           '-append', 'console=ttyAMA0 rdinit=/init iommu.passthrough=0 iommu.strict=1 loglevel=7',
           '-device', 'edu,dma_mask=0xffffffff', '-trace', 'enable=smmuv3_translate_success', '-D', str(trace)]
    (out / f'{mode}-command.json').write_text(json.dumps(cmd, indent=2))
    with serial.open('wb') as f:
        try:
            status = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT, timeout=timeout).returncode
        except subprocess.TimeoutExpired:
            status = 'timeout'
    serial_text = serial.read_text(errors='replace')
    trace_text = trace.read_text(errors='replace') if trace.exists() else ''
    return assess(serial_text, trace_text + '\n' + serial_text, status, control)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--kernel', required=True, type=Path)
    p.add_argument('--module', required=True, type=Path)
    p.add_argument('--clang', default='/usr/lib/llvm-20/bin/clang')
    p.add_argument('--cpus', type=int, choices=(1, 2, 4, 8), default=8)
    p.add_argument('--timeout', type=int, choices=range(30, 301), default=120, metavar='30..300')
    args = p.parse_args()
    qemu = shutil.which('qemu-system-aarch64')
    if not qemu or not args.kernel.is_file() or not args.module.is_file():
        p.error('QEMU and matching Linux Image/module are required')
    kernel, module = args.kernel.resolve(), args.module.resolve()
    root = Path.home() / 'workspace'
    root.mkdir(exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix='cybert-smmuv3-reference-', dir=root))
    print(f'Evidence: {out}', flush=True)
    source = Path(__file__).with_name('smmuv3_reference') / 'init.S'
    init = out / 'init'
    subprocess.run([args.clang, '--target=aarch64-linux-gnu', '-nostdlib', '-static', '-fuse-ld=lld', '-Wl,-e,_start', str(source), '-o', str(init)], check=True)
    ramfs = out / 'initramfs.cpio'
    ramfs.write_bytes(make_initramfs(init.read_bytes(), module.read_bytes()))
    before = {str(path): sha(path) for path in (kernel, module, ramfs)}
    positive = run(qemu, kernel, ramfs, out, args.cpus, args.timeout, False)
    negative = run(qemu, kernel, ramfs, out, args.cpus, args.timeout, True)
    unchanged = all(sha(Path(path)) == digest for path, digest in before.items())
    report = {'input_sha256': before, 'inputs_unchanged': unchanged, 'positive': positive, 'negative': negative,
              'scope': 'Independent Linux reference, QEMU PCI EDU and SMMUv3 only; no XNU device integration'}
    report['reference_passed'] = unchanged and positive['translated_dma_verified'] and negative['control_rejected_before_dma']
    (out / 'assessment.json').write_text(json.dumps(report, indent=2))
    print(json.dumps(report, indent=2))
    if not report['reference_passed']:
        raise SystemExit('SMMUv3 reference NOT confirmed; inspect evidence')


if __name__ == '__main__':
    main()
