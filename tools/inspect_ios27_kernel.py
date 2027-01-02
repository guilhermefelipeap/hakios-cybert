"""Read-only Mach-O and XNUP metadata: not a PAC or FIPS certification."""
import argparse
import hashlib
import json
import struct
from pathlib import Path

MH_MAGIC_64 = 0xFEEDFACF
CPU_TYPE_ARM64 = 0x0100000C
LC_SEGMENT_64 = 0x19
LC_DYLD_CHAINED_FIXUPS = 0x80000034
CHAINED_PTR_ARM64E_KERNEL = 7


def inspect_fixups(data, offset, size):
    """Inspect the bounded starts metadata, not or modify the pointer chains."""
    if size < 32 or offset > len(data) or size > len(data) - offset:
        raise ValueError('Chained fixups payload is outside the Mach-O')
    version, starts, _, _, imports, _, _ = struct.unpack_from('<7I', data, offset)
    if starts < 28 or starts > size - 4:
        raise ValueError('Invalid chained fixups starts offset')
    start = offset + starts
    end = offset + size
    seg_count = struct.unpack_from('<I', data, start)[0]
    table_end = start + 4 + 4 * seg_count
    if table_end > end:
        raise ValueError('Truncated chained fixups segment table')
    formats = set()
    populated_pages = 0
    for i in range(seg_count):
        rel = struct.unpack_from('<I', data, start+4+4*i)[0]
        if not rel:
            continue
        at = start + rel
        if at < table_end or at + 22 > end:
            raise ValueError('Invalid chained fixups segment offset')
        seg_size, page_size, fmt, _, _, npage = struct.unpack_from('<IHHQIH', data, at)
        if seg_size < 22 + 2*npage or at + seg_size > end or not page_size or page_size & (page_size-1):
            raise ValueError('Invalid chained fixups segment metadata')
        formats.add(fmt)
        entry_count = (seg_size - 22) // 2
        for page in range(npage):
            page_start = struct.unpack_from('<H', data, at+22+2*page)[0]
            if page_start == 0xFFFF:
                continue
            populated_pages += 1
            if page_start & 0x8000:
                idx = page_start & 0x7FFF
                if idx < npage or idx >= entry_count:
                    raise ValueError('Invalid chained fixups overflow index')
                while idx < entry_count:
                    entry = struct.unpack_from('<H', data, at+22+2*idx)[0]
                    if (entry & 0x7FFF) >= page_size:
                        raise ValueError('Chained fixups overflow start outside page')
                    if entry & 0x8000:
                        break
                    idx += 1
                else:
                    raise ValueError('Unterminated chained fixups overflow list')
            elif page_start >= page_size:
                raise ValueError('Chained fixups start outside page')
    return {'version': version, 'imports_count': imports, 'pointer_formats': sorted(formats),
            'populated_pages': populated_pages,
            'loader_chain_format_candidate': version == 0 and imports == 0 and
            formats == {CHAINED_PTR_ARM64E_KERNEL} and populated_pages > 0}


def inspect_kernel(data):
    if len(data) < 32:
        raise ValueError('Truncated Mach-O header')
    magic, cpu, subtype, _, ncmds, cmdbytes, _, _ = struct.unpack_from('<8I', data)
    if magic != MH_MAGIC_64 or cpu != CPU_TYPE_ARM64:
        raise ValueError('Expected a little-endian ARM64 Mach-O kernel')
    limit = 32 + cmdbytes
    if limit > len(data) or ncmds > cmdbytes // 8:
        raise ValueError('Invalid Mach-O load commands')
    pos = 32
    keys = False
    chains = False
    keys_size = 0
    fixups = None
    for _ in range(ncmds):
        if pos + 8 > limit:
            raise ValueError('Truncated Mach-O command')
        cmd, size = struct.unpack_from('<II', data, pos)
        if size < 8 or size % 8 or pos + size > limit:
            raise ValueError('Invalid Mach-O command size')
        if cmd == LC_SEGMENT_64:
            if size < 72:
                raise ValueError('Truncated segment command')
            nsect = struct.unpack_from('<I', data, pos + 64)[0]
            if 72 + 80 * nsect > size:
                raise ValueError('Truncated section table')
            for i in range(nsect):
                name, seg = struct.unpack_from('<16s16s', data, pos + 72 + 80*i)
                if name.rstrip(b'\0') == b'__pac_keys' and seg.rstrip(b'\0') == b'__DATA':
                    keys = True
                    keys_size = struct.unpack_from('<Q', data, pos+72+80*i+40)[0]
        elif cmd == LC_DYLD_CHAINED_FIXUPS:
            if size < 16 or chains:
                raise ValueError('Truncated chained fixups command')
            chains = True
            off, length = struct.unpack_from('<II', data, pos+8)
            if off < limit:
                raise ValueError('Chained fixups overlaps Mach-O header')
            fixups = inspect_fixups(data, off, length)
        pos += size
    if pos != limit:
        raise ValueError('Mach-O command count/size mismatch')
    base_subtype = subtype & 0xFFFFFF
    return {'sha256': hashlib.sha256(data).hexdigest(), 'bytes': len(data),
            'cpu_type': f'0x{cpu:08x}', 'cpu_subtype': f'0x{subtype:08x}',
            'architecture': 'ARM64e' if base_subtype == 2 else 'ARM64',
            'pac_keys_section': keys, 'chained_fixups_command': chains,
            'native_pac_metadata_present': base_subtype == 2 and keys and chains,
            'pac_keys_section_bytes': keys_size,
            'chained_fixups_metadata': fixups,
            'loader_pac_metadata_candidate': bool(base_subtype == 2 and keys_size >= 80 and
                fixups and fixups['loader_chain_format_candidate']),
            'runtime_pac_verified': False}


def read_xnup(data):
    if len(data) > 64 << 20 or len(data) < 32 or struct.unpack_from('<4sI', data) != (b'XNUP', len(data)-8):
        raise ValueError('Invalid XNUP payload')
    items = {}
    at = 8
    while at + 24 <= len(data):
        raw_name, size, reserved = struct.unpack_from('<16sII', data, at)
        at += 24
        name = raw_name.rstrip(b'\0')
        if not name:
            if size or reserved or at != len(data):
                raise ValueError('Invalid XNUP terminator')
            return items
        padded = (size + 15) & ~15
        if reserved or name in items or at + padded > len(data):
            raise ValueError('Invalid or duplicate XNUP entry')
        if any(data[at+size:at+padded]):
            raise ValueError('Invalid XNUP padding')
        items[name] = data[at:at+size]
        at += padded
    raise ValueError('Missing XNUP terminator')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('image', type=Path)
    parser.add_argument('--payload', action='store_true', help='Read kernel entry from XNUP')
    args = parser.parse_args()
    data = args.image.read_bytes()
    if args.payload:
        data = read_xnup(data)[b'kernel']
    print(json.dumps(inspect_kernel(data), indent=2))
