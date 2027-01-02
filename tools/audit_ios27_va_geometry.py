"""Read-only ARM64 VA configuration inventory for the assembled XNU source.

The geometry calculation uses a supplied reference TCR, never a claimed live
register read. No binaries, keys, source files or boot settings are modified.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct


FIELD_MASK = 0x7fffffffff8
ROOT_NAMES = ('gT0Sz', 'gT1Sz', 'arm64_root_pgtable_level', 'arm64_root_pgtable_num_ttes')
GROUPS = {
    'ttbr0_size_and_granule': re.compile(r'\b(?:T0SZ\w*|TCR_\w*T0SZ\w*|TCR_\w*TG0\w*|ARM64_\w*VA_BITS\w*|USER_VA_BITS\w*)\b'),
    'table_shape': re.compile(r'\b(?:ARM(?:64)?_TT_L[0-3]_(?:SHIFT|SIZE|ENTRIES|NUM_ENTRIES|INDEX_MASK|OFFSET_MASK)|ARM(?:64)?_TTBR0_\w+|ARM(?:64)?_TT_ROOT_\w+|PMAP_\w*ROOT_\w+|PT_INDEX_MAX)\b'),
    'user_bounds': re.compile(r'\b(?:MACH_VM_MAX_ADDRESS|VM_MAX_USER_ADDRESS|VM_MAX_ADDRESS|VM_MAX_ADDRESS64|VM_MAX_ADDRESS_64|VM_MAX_ADDRESS_32)\b'),
    'tcr_writes': re.compile(r'\b(?:msr\s+TCR_EL1|(?:arm64|set|write|update)_\w*tcr\w*|__builtin_arm_wsr64\s*\(\s*"TCR_EL1")', re.I),
}


def compiled_geometry(data):
    """Read only four named 64-bit constants from the linked Mach-O."""
    if len(data) < 32:
        raise ValueError('truncated Mach-O')
    magic, cpu, _, _, count, cmdbytes, _, _ = struct.unpack_from('<8I', data)
    end = 32 + cmdbytes
    if magic != 0xfeedfacf or cpu != 0x0100000c or end > len(data) or count > cmdbytes//8:
        raise ValueError('invalid ARM64 Mach-O header')
    segments, symtab, pos = [], None, 32
    for _ in range(count):
        if pos + 8 > end:
            raise ValueError('truncated load command')
        cmd, size = struct.unpack_from('<2I', data, pos)
        if size < 8 or pos + size > end:
            raise ValueError('invalid load command size')
        if cmd == 0x19:
            if size < 72:
                raise ValueError('truncated segment')
            va, vs, off, fs = struct.unpack_from('<4Q', data, pos+24)
            if off + fs > len(data) or fs > vs:
                raise ValueError('invalid segment bounds')
            segments.append((va, off, fs))
        elif cmd == 2:
            if size < 24 or symtab is not None:
                raise ValueError('invalid symbol table command')
            symtab = struct.unpack_from('<4I', data, pos+8)
        pos += size
    if pos != end:
        raise ValueError('load command size mismatch')
    result = {}
    if symtab:
        off, n, stroff, strsize = symtab
        if off + n*16 > len(data) or stroff + strsize > len(data):
            raise ValueError('invalid symbol table bounds')
        names = {('_'+name).encode(): name for name in ROOT_NAMES}
        strings = bytes(data[stroff:stroff+strsize])
        for i in range(n):
            strx, typ, sect, _, va = struct.unpack_from('<IBBHQ', data, off+i*16)
            if typ & 0xe0 or typ & 0x0e != 0x0e or not sect or strx >= len(strings):
                continue
            stop = strings.find(b'\0', strx, min(len(strings), strx+80))
            if stop < 0 or strings[strx:stop] not in names:
                continue
            name = names[strings[strx:stop]]
            for start, fileoff, fs in segments:
                if start <= va and va-start+8 <= fs:
                    value = struct.unpack_from('<Q', data, fileoff+va-start)[0]
                    if name in result and result[name] != value:
                        raise ValueError(f'ambiguous symbol {name}')
                    result[name] = value
                    break
    return {'kernel_sha256': hashlib.sha256(data).hexdigest(), 'linked_initial_values': result,
            'missing': [name for name in ROOT_NAMES if name not in result],
            'scope': 'File-backed linked initial values only; not live TCR or selected process pmap'}


def root_consumers(root):
    groups = {
        'root_geometry_consumers': re.compile(r'\b(?:arm64_root_pgtable_level|arm64_root_pgtable_num_ttes|PGTABLE_ADDR_BITS|PMAP_ROOT_ALLOC_SIZE)\b'),
        'feature_definitions': re.compile(r'^\s*#\s*(?:define|undef)\s+(?:HAS_ARM_INDEPENDENT_TNSZ|__ARM_16K_PG__|__ARM_MIXED_PAGE_SIZE__|__ARM64_PMAP_(?:KERN_)?SUBPAGE_L1__|EXTENDED_USER_VA_SUPPORT)\b'),
    }
    result = {name: [] for name in groups}
    for directory in ('osfmk/arm', 'osfmk/arm64', 'osfmk/conf', 'pexpert'):
        for path in sorted((root/directory).rglob('*')):
            if path.is_symlink() or not path.is_file() or path.suffix.lower() not in ('.h', '.c', '.s', '.inc', '.conf'):
                continue
            rel = path.relative_to(root).as_posix()
            if '/sptm/' in rel:
                continue
            for i, line in enumerate(path.read_text(errors='replace').splitlines(), 1):
                for group, regex in groups.items():
                    if regex.search(line):
                        result[group].append(f'{rel}:{i}: {line.strip()}')
    return {'groups': result, 'scope': 'Non-SPTM source uses and conditional definitions; not preprocessor output'}

# These anchors are deliberately from the actual source report, not inferred
# from an unrelated XNU tag. Surrounding guards are needed before proposing
# any VA-width change; individual #define matches are insufficient.
CONTEXT = {
    'osfmk/arm64/proc_reg.h': [(1108, 1210)],
    'osfmk/arm/pmap/pmap.c': [(236, 315), (402, 460), (7936, 7972), (12948, 12966)],
    'osfmk/arm64/machine_routines_asm.s': [(390, 439)],
    'osfmk/mach/arm/vm_param.h': [(135, 164), (286, 300)],
}


def context(root):
    result = []
    for rel, ranges in CONTEXT.items():
        path = root / rel
        if not path.is_file():
            result.append({'file': rel, 'missing': True})
            continue
        lines = path.read_text(errors='replace').splitlines()
        for lo, hi in ranges:
            result.append({'file': rel, 'start': lo, 'end': min(hi, len(lines)),
                           'text': '\n'.join(f'{i+1}: {lines[i]}' for i in range(lo-1, min(hi, len(lines))))})
    # Show references to dynamic VA width variables without asserting that any
    # particular conditional was compiled in.
    path = root/'osfmk/arm64/arm_vm_init.c'
    if path.is_file():
        for i, line in enumerate(path.read_text(errors='replace').splitlines(), 1):
            if re.search(r'\bgT[01]Sz\b', line):
                result.append({'file': 'osfmk/arm64/arm_vm_init.c', 'start': i, 'end': i, 'text': line.strip()})
    marker = root/'BUILD/obj/hakios-arch'
    return {'contexts': result,
            'build_arch_marker': marker.read_text(errors='replace')[:500].strip() if marker.is_file() else None,
            'scope': 'Exact source guard excerpts; not live TCR or preprocessor proof'}


def geometry(tcr, field=FIELD_MASK):
    t0sz = tcr & 0x3f
    tg0 = (tcr >> 14) & 3
    page_bits = {0: 12, 1: 16, 2: 14}.get(tg0)
    va_bits = 64 - t0sz
    target_bits = field.bit_length()
    overlap = field & ~((1 << va_bits) - 1)
    def shape(bits):
        if page_bits is None or bits <= page_bits:
            return None
        index_bits = page_bits - 3
        levels = (bits - page_bits + index_bits - 1) // index_bits
        root_bits = bits - page_bits - (levels - 1) * index_bits
        return {'walk_levels': levels, 'root_index_bits': root_bits, 'root_entries': 1 << root_bits}
    return {'reference_tcr': hex(tcr), 'reference_only_not_live': True,
            't0sz': t0sz, 'ttbr0_va_bits': va_bits, 'tg0': tg0, 'page_bits': page_bits,
            'packed_field_mask': hex(field), 'packed_field_bits': target_bits,
            'field_bits_above_va': hex(overlap),
            'reference_table_shape': shape(va_bits),
            'hypothetical_field_width_table_shape': shape(target_bits),
            'scope': 'Arithmetic field/layout comparison, not supported TCR settings or a PAC security assessment'}


def inventory(root, limit=65):
    results = {group: [] for group in GROUPS}
    totals = dict.fromkeys(GROUPS, 0)
    candidates = []
    for folder in ('osfmk/arm', 'osfmk/arm64', 'osfmk/mach/arm', 'osfmk/conf', 'pexpert/arm', 'pexpert/arm64'):
        candidates.extend(p for p in (root/folder).rglob('*')
                          if p.is_file() and not p.is_symlink() and p.suffix.lower() in ('.h', '.c', '.s', '.inc', '.conf'))
    for path in sorted(set(candidates)):
        rel = str(path.relative_to(root)).replace('\\', '/')
        if '/sptm/' in rel:
            continue  # the current candidate was built without SPTM
        for i, line in enumerate(path.read_text(errors='replace').splitlines(), 1):
            for group, pattern in GROUPS.items():
                if not pattern.search(line):
                    continue
                totals[group] += 1
                results[group].append({'file': rel, 'line': i, 'text': line.strip()[:260]})
    # Prefer definitions and startup code over dozens of routine call sites.
    for group, hits in results.items():
        hits.sort(key=lambda hit: (not hit['text'].startswith('#define'),
                  Path(hit['file']).name not in ('proc_reg.h', 'vm_param.h', 'start.s', 'arm_vm_init.c'),
                  hit['file'], hit['line']))
        results[group] = hits[:limit]
    return {'groups': results, 'total_matches': totals,
            'truncated': {g: totals[g] > len(results[g]) for g in GROUPS},
            'scope': 'Source matches only, not preprocessed configuration or live register state'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('xnu_source', type=Path)
    p.add_argument('--reference-tcr', type=lambda s: int(s, 0), help='Known reference value, not a live read')
    p.add_argument('--limit', type=int, default=65)
    p.add_argument('--context', action='store_true', help='Show guarded definitions and pmap switch context from this build')
    p.add_argument('--root-consumers', action='store_true', help='Show pmap root geometry consumers and feature definitions')
    p.add_argument('--kernel', type=Path, help='Read named geometry constants from the exact linked Mach-O')
    args = p.parse_args()
    if not (args.xnu_source/'osfmk/arm64').is_dir() or not 1 <= args.limit <= 200:
        p.error('invalid XNU source directory or result limit')
    if args.reference_tcr is not None and not 0 <= args.reference_tcr < 1 << 64:
        p.error('invalid reference TCR')
    if args.context and args.root_consumers:
        p.error('choose context or root consumers')
    report = context(args.xnu_source) if args.context else root_consumers(args.xnu_source) if args.root_consumers else inventory(args.xnu_source, args.limit)
    if args.kernel:
        report['compiled_geometry'] = compiled_geometry(args.kernel.read_bytes())
    if args.reference_tcr is not None:
        report['reference_geometry'] = geometry(args.reference_tcr)
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
