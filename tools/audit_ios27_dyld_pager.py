"""Read the actual assembled XNU source for the next dyld ABI diagnosis.

No compilation, source changes, cache changes, or access to key values.
Print bounded excerpts of relevant function definitions and build macros.
"""
import argparse
import json
from pathlib import Path
import re


TARGETS = {
    'pmap_sign_user_ptr': ('osfmk/arm', 'osfmk/arm64', 'osfmk/vm'),
    'pmap_auth_user_ptr': ('osfmk/arm', 'osfmk/arm64', 'osfmk/vm'),
    'arm_user_jop_disabled': ('osfmk/arm', 'osfmk/arm64'),
    'vm_shared_region_slide_page_v5': ('osfmk/vm',),
    'fixupCachePageAuth64': ('osfmk/vm',),
    'signPointer': ('osfmk/vm',),
    'vm_shared_region_start_address': ('osfmk/vm',),
    'vm_shared_region_update_task': ('osfmk/vm',),
}


def locate(root, name, dirs):
    # Include inline header definitions, not only out-of-line definitions.
    pattern = re.compile(r'^\s*(?:[\w*]+\s+)*'+re.escape(name)+r'\s*\(')
    results = []
    for folder in dirs:
        for path in sorted((root/folder).rglob('*')):
            if path.is_symlink() or path.suffix not in ('.c', '.h') or not path.is_file():
                continue
            lines = path.read_text(errors='replace').splitlines()
            for idx, line in enumerate(lines):
                if not pattern.search(line):
                    continue
                # Reject declarations; preserve implementation and surrounding
                # conditional guards. Cap output for large functions.
                header = '\n'.join(lines[idx:idx+16])
                if '{' not in header or (';' in header and header.index(';') < header.index('{')):
                    continue
                start, stop = max(0, idx-8), min(len(lines), idx+80)
                results.append({'file': str(path.relative_to(root)), 'definition_line': idx+1,
                                'sptm_path': 'sptm' in path.relative_to(root).parts,
                                'excerpt': '\n'.join(f'{i+1}: {lines[i]}' for i in range(start, stop))})
    # Report non-SPTM paths first; never let the SPTM definition hide them.
    return sorted(results, key=lambda item: item['sptm_path'])[:8]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('xnu_source', type=Path)
    parser.add_argument('--focus', action='store_true', help='Only previously missing definitions and trace configuration')
    args = parser.parse_args()
    root = args.xnu_source.resolve()
    if not (root/'osfmk/vm/vm_shared_region.c').is_file():
        parser.error('Expected the assembled XNU source directory')
    focus = {'pmap_sign_user_ptr', 'pmap_auth_user_ptr', 'arm_user_jop_disabled', 'vm_shared_region_update_task'}
    result = {name: locate(root, name, dirs) for name, dirs in TARGETS.items()
              if not args.focus or name in focus}
    result['shared_region_trace_configuration'] = []
    for rel in ('osfmk/vm/vm_shared_region.c', 'osfmk/vm/vm_shared_region.h'):
        path = root/rel
        if not path.is_file():
            continue
        for i, line in enumerate(path.read_text(errors='replace').splitlines(), 1):
            if re.search(r'(?:TUNABLE|SYSCTL|PE_parse_boot_argn|extern|\bint\b|#define).*shared_region.*trace', line, re.I):
                result['shared_region_trace_configuration'].append({'file': rel, 'line': i, 'text': line.strip()})
    if args.focus:
        print(json.dumps(result, indent=2))
        return
    result['pager_signing_sites'] = []
    for rel in ('osfmk/vm/vm_shared_region.c', 'osfmk/vm/vm_dyld_pager.c'):
        path = root/rel
        if not path.is_file():
            continue
        lines = path.read_text(errors='replace').splitlines()
        for i, line in enumerate(lines):
            if re.search(r'pmap_sign_user_ptr\(|pmap_batch_sign_user_ptr\(|si->si_ptrauth &&|pager->dyld_a_key == 0', line):
                result['pager_signing_sites'].append({'file': rel, 'line': i+1, 'excerpt': '\n'.join(
                    f'{j+1}: {lines[j]}' for j in range(max(0,i-7), min(len(lines),i+8)))})
    asm = root/'osfmk/arm64/machine_routines_asm.s'
    if asm.is_file():
        lines = asm.read_text(errors='replace').splitlines()
        result['user_jop_key_switch'] = []
        for i, line in enumerate(lines):
            if re.search(r'^LEXT\(ml_(?:enable|disable)_user_jop_key\)', line):
                result['user_jop_key_switch'].append({'line': i+1, 'excerpt': '\n'.join(
                    f'{j+1}: {lines[j]}' for j in range(max(0,i-3), min(len(lines),i+38)))})
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
