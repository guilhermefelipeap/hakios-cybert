"""Compare local ARM64 Mach-O kernel containers and build metadata, read-only.

No code extraction, loading, modification, signature verification or claim of
binary compatibility. The output deliberately excludes addresses and symbols.
"""
import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

from inspect_ios27_kernel import CPU_TYPE_ARM64, MH_MAGIC_64, read_xnup

LC_SEGMENT_64 = 0x19
LC_BUILD_VERSION = 0x32
LC_FILESET_ENTRY = 0x80000035
LC_DYLD_CHAINED_FIXUPS = 0x80000034
FILE_TYPES = {2: 'MH_EXECUTE', 11: 'MH_KEXT_BUNDLE', 12: 'MH_FILESET'}
SECURITY_NAMES = ('AppleMobileFileIntegrity', 'AppleImage4', 'AppleSEP', 'AppleKeyStore', 'TrustCache')


def packed_version(value):
    return f'{value >> 16}.{(value >> 8) & 255}.{value & 255}'


def macho_metadata(data, base=0, allow_fileset=True):
    if base < 0 or base + 32 > len(data):
        raise ValueError('Truncated Mach-O header')
    magic, cpu, subtype, filetype, count, size, flags, _ = struct.unpack_from('<8I', data, base)
    if magic != MH_MAGIC_64 or cpu != CPU_TYPE_ARM64:
        raise ValueError('Expected decompressed little-endian ARM64 Mach-O')
    pos, end = base+32, base+32+size
    if end > len(data) or count > size//8:
        raise ValueError('Invalid load command region')
    build, segments, fileset, identities, offsets = [], [], [], set(), set()
    chains = False
    pac_section = False
    for _ in range(count):
        if pos+8 > end:
            raise ValueError('Truncated load command')
        cmd, length = struct.unpack_from('<II', data, pos)
        if length < 8 or length % 8 or pos+length > end:
            raise ValueError('Invalid load command size')
        if cmd == LC_BUILD_VERSION:
            if length < 24:
                raise ValueError('Truncated build-version command')
            platform, minimum, sdk, tools = struct.unpack_from('<4I', data, pos+8)
            if 24+8*tools != length:
                raise ValueError('Invalid build-version tool table')
            build.append({'platform': platform, 'minimum_os': packed_version(minimum),
                          'sdk': packed_version(sdk)})
        elif cmd == LC_SEGMENT_64:
            if length < 72:
                raise ValueError('Truncated segment command')
            nsects = struct.unpack_from('<I', data, pos+64)[0]
            if length != 72+80*nsects:
                raise ValueError('Invalid segment section table')
            name = data[pos+8:pos+24].split(b'\0',1)[0].decode('ascii', 'replace')
            segments.append(name)
            for i in range(nsects):
                start = pos+72+i*80
                if data[start:start+16].split(b'\0',1)[0] == b'__pac_keys':
                    pac_section = True
        elif cmd == LC_DYLD_CHAINED_FIXUPS:
            if length != 16 or chains:
                raise ValueError('Invalid chained-fixups command')
            chains = True
        elif cmd == LC_FILESET_ENTRY:
            if not allow_fileset or filetype != 12 or length < 32:
                raise ValueError('Unexpected fileset entry')
            _, off, nameoff, _ = struct.unpack_from('<QQII', data, pos+8)
            if nameoff < 32 or nameoff >= length or off < end or off+32 > len(data):
                raise ValueError('Fileset name or child bounds invalid')
            tail = data[pos+nameoff:pos+length]
            if b'\0' not in tail or not tail.split(b'\0',1)[0]:
                raise ValueError('Unterminated or empty fileset name')
            name = tail.split(b'\0',1)[0].decode('ascii')
            if name in identities or off in offsets:
                raise ValueError('Duplicate fileset entry')
            identities.add(name)
            offsets.add(off)
            fileset.append((name, off))
        pos += length
    if pos != end:
        raise ValueError('Load-command count and size disagree')
    children = []
    for name, off in fileset:
        if name == 'com.apple.kernel' or any(marker.lower() in name.lower() for marker in SECURITY_NAMES):
            child = macho_metadata(data, off, allow_fileset=False)
            children.append({'name': name, 'architecture': child['architecture'],
                             'file_type': child['file_type'], 'build_versions': child['build_versions']})
    return {'architecture': 'ARM64e' if subtype & 0xFFFFFF == 2 else 'ARM64',
            'cpu_subtype': f'0x{subtype:08x}', 'file_type': FILE_TYPES.get(filetype, str(filetype)),
            'flags': f'0x{flags:08x}', 'build_versions': build,
            'segment_names': sorted(set(segments)), 'pac_keys_section_present': pac_section,
            'chained_fixups_command_present': chains, 'fileset_entry_count': len(fileset),
            'selected_fileset_entries': children}


def inspect(data):
    result = macho_metadata(data)
    versions = sorted({v.decode('ascii') for v in re.findall(
        rb'Darwin Kernel Version [0-9.]+:[\x20-\x7e]{1,240}', data)})
    return dict(result, bytes=len(data), sha256=hashlib.sha256(data).hexdigest(),
                embedded_darwin_version_strings=versions[:8])


def compare(stock, adapted):
    a, b = inspect(stock), inspect(adapted)
    return {'stock': a, 'adapted': b,
            'same_architecture_label': a['architecture'] == b['architecture'],
            'same_container_type': a['file_type'] == b['file_type'],
            'abi_compatibility_verified': False, 'runtime_pac_verified': False,
            'security_compatibility_verified': False,
            'scope': 'Mach-O structure and embedded build metadata only'}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('stock', type=Path)
    parser.add_argument('adapted', type=Path)
    parser.add_argument('--adapted-payload', action='store_true', help='Read adapted kernel from XNUP')
    args = parser.parse_args()
    def bounded_read(path):
        if path.stat().st_size > 256*1024*1024:
            raise ValueError('Image exceeds metadata audit size bound')
        return path.read_bytes()
    adapted = bounded_read(args.adapted)
    if args.adapted_payload:
        adapted = read_xnup(adapted)[b'kernel']
    print(json.dumps(compare(bounded_read(args.stock), adapted), indent=2))
