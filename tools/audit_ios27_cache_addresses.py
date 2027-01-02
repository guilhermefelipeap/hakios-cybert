"""Read original dyld cache mapping metadata, optionally with a measured slide.

Does not extract or modify cache files. Without a measured slide, lookup is
explicitly an unslid comparison, not identification of a runtime instruction.
"""
import argparse
import json
from pathlib import Path
import re
import struct
import subprocess


MAP = struct.Struct('<QQQII')
CRASH = re.compile(r'hakios: crash (\S+)\[(\d+)\] signal (\d+) pc ([0-9a-f]+) lr ([0-9a-f]+) sp ([0-9a-f]+) far ([0-9a-f]+) esr ([0-9a-f]+) slide ([0-9a-f]+)', re.I)


def crash_records(lines):
    result = []
    for line in lines:
        match = CRASH.search(line)
        if not match:
            continue
        process, pid, signal, pc, lr, sp, far, esr, slide = match.groups()
        record = {'process': process, 'pid': int(pid), 'signal': int(signal),
                  **{k: hex(int(v, 16)) for k, v in zip(('pc', 'lr', 'sp', 'far', 'esr', 'slide'), (pc, lr, sp, far, esr, slide))}}
        if record not in result:
            result.append(record)
    return result


def mappings(path):
    size = path.stat().st_size
    with path.open('rb') as f:
        header = f.read(24)
        if len(header) != 24 or not header.startswith(b'dyld_v1'):
            raise ValueError('not a dyld cache header')
        offset, count = struct.unpack_from('<II', header, 16)
        if offset < 24 or count > 4096 or offset + count * MAP.size > size:
            raise ValueError('invalid mapping table bounds')
        f.seek(offset)
        result = []
        for _ in range(count):
            data = f.read(MAP.size)
            if len(data) != MAP.size:
                raise ValueError('truncated mapping table')
            addr, length, fileoff, maxprot, initprot = MAP.unpack(data)
            if not length or addr + length > 1 << 64 or fileoff + length > size:
                raise ValueError('invalid mapping range')
            result.append((addr, length, fileoff, maxprot, initprot))
        return result


def audit(directory, addresses, slide=None):
    files, failures, hits = [], [], []
    for path in sorted(directory.glob('dyld_shared_cache_arm64e*')):
        if path.is_symlink() or not path.is_file():
            continue
        try:
            regions = mappings(path)
        except (OSError, ValueError) as exc:
            failures.append({'file': path.name, 'error': str(exc)})
            continue
        files.append({'file': path.name, 'mappings': len(regions)})
        for start, size, fileoff, maxprot, initprot in regions:
            for address in addresses:
                unslid = address - (slide if slide is not None else 0)
                if start <= unslid < start + size:
                    hits.append({'address': hex(address), 'file': path.name,
                                 'unslid_address': hex(unslid), 'mapping_start': hex(start),
                                 'mapping_end': hex(start + size),
                                 'file_offset': hex(fileoff + unslid - start),
                                 'executable': bool(initprot & 4), 'initial_protection': initprot})
    return {'cache_files_parsed': len(files), 'mapping_count': sum(f['mappings'] for f in files),
            'unparsed_files': failures, 'slide': None if slide is None else hex(slide),
            'lookup_mode': 'unslid comparison only' if slide is None else 'caller-supplied slide',
            'addresses': [hex(a) for a in addresses], 'matches': hits,
            'runtime_mapping_verified': False,
            'scope': 'Static cache mapping metadata only; no PID, instruction or PAC verdict'}


def instruction_window(directory, hit, slide, llvm_mc=None, before=12, after=8):
    if not hit['executable']:
        raise ValueError('mapping is not executable')
    addr = int(hit['unslid_address'], 16)
    if addr % 4:
        raise ValueError('ARM64 instruction address is not aligned')
    lo = max(int(hit['mapping_start'], 16), addr - before * 4)
    hi = min(int(hit['mapping_end'], 16), addr + (after + 1) * 4)
    offset = int(hit['file_offset'], 16) - (addr - lo)
    with (directory / hit['file']).open('rb') as f:
        f.seek(offset)
        raw = f.read(hi - lo)
    if len(raw) != hi - lo or len(raw) % 4:
        raise ValueError('truncated instruction window')
    words = [{'unslid_address': hex(lo+i), 'runtime_address': hex(lo+i+slide),
              'word': f'0x{struct.unpack_from("<I", raw, i)[0]:08x}',
              'selected': lo+i == addr} for i in range(0, len(raw), 4)]
    result = {'file': hit['file'], 'selected_runtime_address': hex(addr+slide), 'words': words}
    selected_word = struct.unpack_from('<I', raw, addr-lo)[0]
    if selected_word & 0xfc000000 == 0x94000000:  # A64 BL imm26
        displacement = selected_word & 0x03ffffff
        if displacement & 0x02000000:
            displacement -= 1 << 26
        result['direct_call_target'] = hex(addr + slide + displacement * 4)
    if llvm_mc is not None:
        source = '\n'.join(' '.join(f'0x{x:02x}' for x in raw[i:i+4]) for i in range(0, len(raw), 4)) + '\n'
        try:
            proc = subprocess.run([str(llvm_mc), '--disassemble', '--triple=aarch64', '-mattr=+pauth'],
                                  input=source, text=True, capture_output=True, timeout=15)
            result['disassembly'] = {'status': proc.returncode, 'output': proc.stdout, 'diagnostic': proc.stderr}
            decoded = [line.strip() for line in proc.stdout.splitlines()
                       if line.strip() and line.strip() != '.text']
            # Do not associate addresses if LLVM skipped an unknown instruction.
            if proc.returncode == 0 and not proc.stderr.strip() and len(decoded) == len(words):
                for word, asm in zip(words, decoded):
                    word['instruction'] = asm
        except (OSError, subprocess.TimeoutExpired) as exc:
            result['disassembly'] = {'error': str(exc)}
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('cache_directory', type=Path)
    p.add_argument('addresses', nargs='*', type=lambda s: int(s, 0))
    p.add_argument('--slide', type=lambda s: int(s, 0), help='Measured slide from the SAME runtime')
    p.add_argument('--crash-log', type=Path, help='Read exact crash PC and slide pairs from serial.log')
    p.add_argument('--llvm-mc', type=Path, help='Optional LLVM llvm-mc executable for bounded instruction decode')
    p.add_argument('--before', type=int, default=12, help='Instructions preceding selected address (0–64)')
    p.add_argument('--after', type=int, default=8, help='Instructions following selected address (0–64)')
    args = p.parse_args()
    if not args.cache_directory.is_dir() or any(a < 0 or a >= 1 << 64 for a in args.addresses):
        p.error('invalid cache directory or address')
    if args.slide is not None and not 0 <= args.slide < 1 << 64:
        p.error('invalid slide')
    if not 0 <= args.before <= 64 or not 0 <= args.after <= 64:
        p.error('instruction window must be between 0 and 64 on each side')
    if args.crash_log:
        if args.addresses or args.slide is not None:
            p.error('use either crash log or explicit addresses/slide')
        with args.crash_log.open(errors='replace') as f:
            records = crash_records(f)
        if not records:
            p.error('no supported crash records found')
        locations = []
        for pc, slide in sorted({(int(r['pc'], 16), int(r['slide'], 16)) for r in records}):
            result = audit(args.cache_directory, [pc], slide)
            result['instruction_windows'] = [instruction_window(args.cache_directory, h, slide, args.llvm_mc, args.before, args.after)
                                             for h in result['matches'] if h['executable']]
            locations.append(result)
        print(json.dumps({'crashes': records, 'locations': locations,
                          'scope': 'Crash log correlation and original cache bytes, not live memory or PAC verdict'}, indent=2))
    else:
        if not args.addresses:
            p.error('supply addresses or --crash-log')
        result = audit(args.cache_directory, args.addresses, args.slide)
        if args.llvm_mc is not None:
            if args.slide is None:
                p.error('--llvm-mc requires a measured slide or crash log')
            result['instruction_windows'] = [instruction_window(args.cache_directory, h, args.slide, args.llvm_mc, args.before, args.after)
                                             for h in result['matches'] if h['executable']]
        print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
