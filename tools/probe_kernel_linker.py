"""Link a synthetic ARM64e fixture in kernel mode; never execute the result."""
import argparse
import json
import os
import tempfile
from pathlib import Path

from probe_arm64e_toolchain import AUTH_ASM, object_metadata, run_command, invocation_path
from inspect_ios27_kernel import inspect_kernel
from audit_ios27_kernel_abi import macho_metadata


def format7_candidate(metadata, container):
    fixups = metadata.get('chained_fixups_metadata') or {}
    return (container.get('file_type') == 'MH_EXECUTE' and
            metadata.get('architecture') == 'ARM64e' and
            metadata.get('chained_fixups_command') is True and
            fixups.get('loader_chain_format_candidate') is True)


def probe(clang, linker):
    result = {'linker': str(linker), 'experiments': [], 'kernel_linker_verified': False,
              'kernel_boot_verified': False, 'format7_fixture_confirmed': False,
              'scope': 'Synthetic link metadata only; no XNU, no boot, no security validation'}
    env = os.environ.copy()
    with tempfile.TemporaryDirectory(prefix='cybert-kernel-link-') as tmp:
        t = Path(tmp)
        source, obj = t/'fixture.S', t/'fixture.o'
        source.write_text(AUTH_ASM, encoding='ascii')
        result['compile'] = run_command([clang, '-target', 'arm64e-apple-ios16.5', '-c', source, '-o', obj], env)
        if result['compile']['status'] != 0:
            return result
        result['object'] = object_metadata(obj.read_bytes())
        if not result['object']['authenticated_pointer_relocations']:
            return result
        for name, flags in (
            ('kernel-static-pie', ['-kernel','-static','-pie','-e','_entry']),
            ('kernel-static', ['-kernel','-static','-e','_entry']),
            ('kext-fixture', ['-kext']),
        ):
            file = t/(name+'.macho')
            record = {'mode': name, 'link': run_command([linker, '-arch', 'arm64e', '-platform_version', 'ios',
                '16.5', '16.5', *flags, '-fixup_chains', '-o', file, obj], env)}
            result['experiments'].append(record)
            if record['link']['status'] != 0:
                continue
            try:
                data = file.read_bytes()
                record['container'] = macho_metadata(data)
                record['metadata'] = inspect_kernel(data)
                record['format7_kernel_fixture'] = format7_candidate(record['metadata'], record['container'])
                result['format7_fixture_confirmed'] |= record['format7_kernel_fixture']
            except (OSError, ValueError) as exc:
                record['metadata_error'] = str(exc)
    return result


if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--clang', type=Path, required=True)
    p.add_argument('--linker', type=Path, required=True)
    a = p.parse_args()
    print(json.dumps(probe(invocation_path(a.clang), invocation_path(a.linker)), indent=2))
