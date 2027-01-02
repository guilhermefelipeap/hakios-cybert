"""Cybert 24B119 host staging. Never writes a device or modifies an IPSW."""
import argparse
import plistlib
import re
import struct
import subprocess
import sys
import zipfile
from pathlib import Path
from tempfile import TemporaryDirectory

BASE = Path(__file__).resolve().parents[2]
BOOT = BASE / 'upstream/hakios-xnu-kernel/arch/arm64/boot'
MIB = 1 << 20


def constant(name):
    source = (BOOT / 'src/conventions.h').read_text(encoding='utf8')
    match = re.search(r'^#define\s+' + name + r'\s+(0x[\da-fA-F]+)ULL\b', source, re.M)
    if not match:
        raise ValueError('Unknown loader constant ' + name)
    return int(match[1], 16)


def measured_window(log):
    if re.findall(r'(?m)^\s*platform\s+(\S+)', log) != ['cybert']:
        raise ValueError('Expected one platform cybert marker, not an emulator or another board')
    # window.c prints hexadecimal values even without a 0x prefix.
    field = r'((?:0x)?[0-9a-f]+)'
    pattern = rf'phys window {field} size {field}, claim status {field}\b'
    claims = re.findall(pattern, log, re.I)
    if len(claims) != 1:
        raise ValueError('Supply a single XNULOADER boot log with one window claim')
    base, size, status = (int(x, 16) for x in claims[0])
    align = constant('BASE_ALIGN')
    if status or base % align or size % align or not 0 < size <= constant('MAX_MEM_SIZE'):
        raise ValueError('Unsuccessful, unaligned or oversized window claim')
    end = base + size
    # stage1.c phone allocator and 12 GiB Cybert DRAM. The shim only checks
    # AllocateAddress alignment, so status alone cannot prove non-overlap.
    if base < 0x90000000 or end > 0x340000000:
        raise ValueError('Outside Cybert DRAM or overlapping the EFI allocator')
    payload = constant('PAYLOAD_BASE')
    for start, length in [(payload, constant('PAYLOAD_MAX_SIZE')), (0xfd91f000, 0xd00000)]:
        if base < start + length and start < end:
            raise ValueError('Window overlaps XNUP or framebuffer')
    return base, size // MIB


def capacity(window):
    if not 0 < window <= 12288:
        raise ValueError('Invalid contiguous window for Cybert')
    return max(0, min(window * MIB, constant('MAX_MEM_SIZE'))
               - constant('RESIDENT_RD_OFFSET') - constant('RESIDENT_RD_RESERVE'))


TARGET_VERSION = '27.2'
TARGET_BUILD = '24B119'
TARGET_PRODUCT = 'iPhone14,3'
REQUIRED_COMPONENTS = ('OS', 'Cryptex1,SystemOS', 'Cryptex1,AppOS',
                       'KernelCache', 'DeviceTree')


def validate_manifest(manifest):
    if (manifest.get('ProductVersion'), manifest.get('ProductBuildVersion')) != (
            TARGET_VERSION, TARGET_BUILD):
        raise ValueError(f'Expected iOS {TARGET_VERSION} build {TARGET_BUILD}')
    if TARGET_PRODUCT not in manifest.get('SupportedProductTypes', []):
        raise ValueError('Unexpected product')


def inventory_ipsw(path):
    """Read only the manifest and ZIP directory; never expand archives."""
    with zipfile.ZipFile(path) as archive:
        manifest = plistlib.loads(archive.read('BuildManifest.plist'))
        validate_manifest(manifest)
        identities = manifest.get('BuildIdentities', [])
        if not identities:
            raise ValueError('No build identities')
        components = {}
        for key in REQUIRED_COMPONENTS:
            paths = {identity.get('Manifest', {}).get(key, {}).get('Info', {}).get('Path')
                     for identity in identities}
            if None in paths or len(paths) != 1:
                raise ValueError(f'Missing or ambiguous component: {key}')
            member = paths.pop()
            records = [item for item in archive.infolist() if item.filename == member]
            if len(records) != 1 or records[0].file_size == 0:
                raise ValueError(f'Missing, empty or duplicate archive member: {member}')
            components[key] = (member, records[0].file_size)
        return components


def inspect_ipsw(path):
    components = inventory_ipsw(path)
    print(f'{TARGET_PRODUCT} / iOS {TARGET_VERSION} / {TARGET_BUILD}')
    for key, (member, size) in components.items():
        print(f'{key}: {member} ({size} bytes in archive)')
    print('Archive inventory only; no image extraction, authenticity or boot verification.')
    return components


def inspect_tree(folder):
    """Check structural prerequisites for an independently prepared local tree."""
    folder = folder.resolve()
    with (folder / 'BuildManifest.plist').open('rb') as stream:
        validate_manifest(plistlib.load(stream))
    system = folder / 'rootfs/System/Library/CoreServices/SystemVersion.plist'
    with system.open('rb') as stream:
        version = plistlib.load(stream)
    if (version.get('ProductVersion'), version.get('ProductBuildVersion')) != (
            TARGET_VERSION, TARGET_BUILD):
        raise ValueError('Rootfs version does not match the target build')
    required = ('rootfs/sbin/launchd', 'DeviceTree.bin', 'var.skel')
    for rel in required:
        file = folder / rel
        if not file.is_file() or file.stat().st_size == 0:
            raise ValueError(f'Missing or empty prepared component: {rel}')
    for rel in ('rootfs', 'cryptex/os', 'cryptex/app'):
        if not (folder / rel).is_dir():
            raise ValueError(f'Missing prepared directory: {rel}')
    dyld = folder / 'dyld/dyld_shared_cache_arm64e'
    if not dyld.is_file() or dyld.stat().st_size == 0:
        raise ValueError('Missing arm64e shared cache')
    print('Prepared tree: target build and required layout found (structural check only).')
    return True


def check_root(root, window):
    size = root.stat().st_size
    with root.open('rb') as f:
        header = f.read(48)
    if header[32:36] != b'NXSB':
        raise ValueError('Expected raw APFS container, not IPSW or AEA')
    block, count = struct.unpack_from('<IQ', header, 36)
    if block not in (4096, 8192, 16384, 32768, 65536) or count * block != size:
        raise ValueError('APFS geometry mismatch')
    page = constant('PAGE_SIZE_MAX')
    if (size + page - 1) // page * page > capacity(window):
        raise ValueError('APFS exceeds resident budget')
    return size


def package(kernel, root, window, output):
    size = check_root(root, window)
    if kernel.stat().st_size > constant('PAYLOAD_MAX_SIZE'):
        raise ValueError('Kernel exceeds XNUP reservation')
    with kernel.open('rb') as f:
        if f.read(8) != struct.pack('<II', 0xfeedfacf, 0x100000c):
            raise ValueError('Expected ARM64 Mach-O kernel')
    # Shennong docs/IOS27.md: compressor limit in 16 KiB pages.
    # No Qualcomm firmware, GPU flags or physical addresses.
    with TemporaryDirectory() as tmp:
        target = Path(tmp) / 'xnup.bin'
        subprocess.run([sys.executable, str(BOOT / 'mkpayload.py'), '-o', str(target),
                        'kernel=' + str(kernel), '--rdres', hex(size),
                        '--cmdline', '-v rd=md0 vm_compression_limit=131072'], check=True)
        data = target.read_bytes()
        if len(data) > constant('PAYLOAD_MAX_SIZE'):
            raise ValueError('XNUP exceeds payload reservation')
        if data[:8] != struct.pack('<4sI', b'XNUP', len(data)-8):
            raise ValueError('Invalid XNUP header')
        with output.open('xb') as out:
            out.write(data)
    print('XNUP only. APFS must be staged separately in RAM.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--ipsw', type=Path, default=BASE / 'iPhone14,3_27.2_24B119_Restore.ipsw')
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--window-mib', type=int, help='Simulation only')
    group.add_argument('--loader-log', type=Path, help='Single Cybert XNULOADER boot log')
    parser.add_argument('--kernel', type=Path)
    parser.add_argument('--apfs', type=Path)
    parser.add_argument('--tree', type=Path, help='Validate an already prepared local IPSW tree')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    try:
        inspect_ipsw(args.ipsw)
        if args.tree:
            inspect_tree(args.tree)
        window = 12288 if args.window_mib is None else args.window_mib
        if args.loader_log:
            base, window = measured_window(args.loader_log.read_text(encoding='utf8', errors='replace'))
            print('Claimed window (MiB):', window, 'resident start:', hex(base + constant('RESIDENT_RD_OFFSET')))
        else:
            print('Simulation only. No measured RAM window.')
        print('Resident APFS ceiling (MiB):', capacity(window) // MIB)
        if args.kernel or args.output:
            if not all((args.kernel, args.apfs, args.output, args.loader_log)):
                parser.error('Packaging requires --kernel --apfs --output and --loader-log')
            package(args.kernel, args.apfs, window, args.output)
        elif args.apfs:
            print('APFS geometry fits (bytes):', check_root(args.apfs, window))
    except (OSError, KeyError, ValueError, zipfile.BadZipFile, subprocess.CalledProcessError) as error:
        parser.error(str(error))
