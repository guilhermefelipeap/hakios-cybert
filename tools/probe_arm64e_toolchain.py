"""Offline ARM64e compiler/linker preflight using only synthetic C code.

No XNU build, SDK download, executable launch, device access or kernel patch.
The linked fixture is a user-format Mach-O, never a bootable kernel.
"""
import argparse
import json
import os
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

from audit_ios27_kernel_abi import macho_metadata
from inspect_ios27_kernel import inspect_kernel

SOURCE = r'''
static int target(int value) { return value + 1; }
int (* volatile fixture_callback)(int) = target;
int entry(void) { return fixture_callback(41); }
'''
AUTH_SOURCE = r'''
#if !__has_builtin(__builtin_ptrauth_sign_constant)
#error Authenticated constant builtin unavailable
#endif
static int target(int value) { return value + 1; }
void * volatile fixture_callback = __builtin_ptrauth_sign_constant((void *)&target, 0, 1234);
int entry(void) { return 0; }
'''
AUTH_ASM = r'''
.text
.p2align 2
.globl _entry
_entry:
    mov w0, #0
    ret
.globl _fixture_target
.p2align 2
_fixture_target:
    ret
.data
.p2align 3
.globl _fixture_callback
_fixture_callback:
    .quad _fixture_target@AUTH(ia,1234,addr)
'''


def invocation_path(path):
    # The wrapper calculates dependency paths relative to its invocation name.
    # In particular do not resolve the symlink from XNUDEPS/host/bin.
    return Path(os.path.abspath(path))


def alternate_candidates(explicit=()):
    home = Path.home()
    roots = [home/'theos', home/'xnu-build/darwin-renoir/build-tools/theos',
             home/'darwin-renoir/build-tools/theos']
    if os.environ.get('THEOS'):
        roots.insert(0, Path(os.environ['THEOS']))
    paths = [invocation_path(p) for p in explicit]
    paths.extend(root/'toolchain/linux/iphone/bin/ld' for root in roots)
    for name in ('ld64', 'arm64-apple-darwin-ld', 'aarch64-apple-darwin-ld'):
        found = shutil.which(name)
        if found:
            paths.append(invocation_path(found))
    return list(dict.fromkeys(p for p in paths if p.is_file() and os.access(p, os.X_OK)))


def object_metadata(data):
    meta = macho_metadata(data)
    if struct.unpack_from('<I', data, 12)[0] != 1:
        raise ValueError('Expected MH_OBJECT')
    count = struct.unpack_from('<I', data, 16)[0]
    pos, types = 32, {}
    for _ in range(count):
        cmd, length = struct.unpack_from('<II', data, pos)
        if cmd == 0x19:
            nsects = struct.unpack_from('<I', data, pos+64)[0]
            for i in range(nsects):
                reloff, nreloc = struct.unpack_from('<II', data, pos+72+i*80+56)
                if nreloc and (reloff < 32 or reloff+8*nreloc > len(data)):
                    raise ValueError('Relocation table outside object')
                for r in range(nreloc):
                    address, info = struct.unpack_from('<II', data, reloff+8*r)
                    if address & 0x80000000:
                        raise ValueError('Unexpected scattered ARM64 relocation')
                    typ = info >> 28
                    types[typ] = types.get(typ, 0)+1
        pos += length
    return {'architecture': meta['architecture'], 'cpu_subtype': meta['cpu_subtype'],
            'relocation_types': types, 'authenticated_pointer_relocations': types.get(11, 0)}


def run_command(command, env):
    try:
        proc = subprocess.run([str(a) for a in command], env=env, text=True,
                              stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=30)
        return {'status': proc.returncode, 'diagnostic': proc.stdout[-12000:]}
    except (OSError, subprocess.TimeoutExpired) as exc:
        return {'status': None, 'diagnostic': str(exc)}


def report_toolchain(clang_dir, wrapper=None, alternatives=()):
    clang, linker = clang_dir/'clang', clang_dir/'ld64.lld'
    env = dict(os.environ, XNU_CLANG_DIR=str(clang_dir))
    # Avoid inheriting kernel-build settings in a control experiment.
    env.pop('XNU_KERNEL_BUILD', None)
    env.pop('XNU_CPU_FLAGS', None)
    candidates = [p for p in alternate_candidates(alternatives) if p.resolve() != linker.resolve()]
    out = {'compiler_version': run_command([clang, '--version'], env),
           'linker_version': run_command([linker, '--version'], env), 'experiments': [],
           'alternate_linkers_detected': [str(p) for p in candidates], 'alternate_link_experiments': []}
    with tempfile.TemporaryDirectory(prefix='cybert-arm64e-compiler-') as scratch:
        temp = Path(scratch)
        src = temp/'fixture.c'
        src.write_text(SOURCE, encoding='ascii')
        auth_src = temp/'authenticated.c'
        auth_src.write_text(AUTH_SOURCE, encoding='ascii')
        asm_src = temp/'authenticated.S'
        asm_src.write_text(AUTH_ASM, encoding='ascii')
        auth_flags = ['-fptrauth-calls', '-fptrauth-returns', '-fptrauth-intrinsics']
        for mode, compiler, arch, arch_flags in (
            ('direct-arm64', clang, 'arm64', ['-target', 'arm64-apple-ios16.5']),
            ('direct-arm64e', clang, 'arm64e', ['-target', 'arm64e-apple-ios16.5']),
            ('direct-arm64e-explicit-pac', clang, 'arm64e', ['-target', 'arm64e-apple-ios16.5', *auth_flags]),
            ('direct-arm64e-assembler', clang, 'arm64e', ['-target', 'arm64e-apple-ios16.5']),
            *((('wrapper-arm64e-mkernel', wrapper, 'arm64e', ['-arch', 'arm64e', '-mkernel']),
               ('wrapper-arm64e-mkernel-explicit-pac', wrapper, 'arm64e', ['-arch', 'arm64e', '-mkernel', *auth_flags])) if wrapper else ())
        ):
            record = {'mode': mode}
            out['experiments'].append(record)
            obj = temp/(mode+'.o')
            image = temp/(mode+'.macho')
            source = asm_src if mode.endswith('assembler') else auth_src if mode.endswith('explicit-pac') else src
            record['compile'] = run_command([compiler, *arch_flags, '-O2', '-ffreestanding',
                '-fno-stack-protector', '-c', source, '-o', obj], env)
            if record['compile']['status'] != 0:
                continue
            try:
                record['object'] = object_metadata(obj.read_bytes())
            except (ValueError, OSError) as exc:
                record['object_error'] = str(exc)
                continue
            if mode.startswith('wrapper-'):
                continue  # this is an object-only kernel compiler fixture
            record['link'] = run_command([linker, '-arch', arch, '-platform_version', 'ios', '16.5', '16.5',
                '-e', '_entry', '-fixup_chains', '-o', image, obj], env)
            if record['link']['status'] == 0:
                try:
                    record['linked_metadata'] = inspect_kernel(image.read_bytes())
                except (ValueError, OSError) as exc:
                    record['linked_metadata_error'] = str(exc)
            if mode == 'direct-arm64e-assembler' and record['object']['authenticated_pointer_relocations']:
                for index, alternate in enumerate(candidates):
                    alternate_image = temp/f'alternate-{index}.macho'
                    result = {'linker': str(alternate),
                              'version': run_command([alternate, '-v'], env)}
                    result['link'] = run_command([alternate, '-arch', 'arm64e', '-platform_version', 'ios',
                        '16.5', '16.5', '-dylib', '-install_name', '@rpath/fixture.dylib', '-fixup_chains',
                        '-o', alternate_image, obj], env)
                    if result['link']['status'] == 0:
                        try:
                            result['linked_metadata'] = inspect_kernel(alternate_image.read_bytes())
                        except (ValueError, OSError) as exc:
                            result['linked_metadata_error'] = str(exc)
                    out['alternate_link_experiments'].append(result)
    out.update(kernel_linker_verified=False, kernel_boot_verified=False,
               scope='Synthetic compiler objects and user-format link only; no kernel built or executed')
    return out


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--clang-dir', type=Path, required=True)
    parser.add_argument('--wrapper', type=Path)
    parser.add_argument('--alternate-linker', action='append', type=Path, default=[],
                        help='Also inspect a locally installed Mach-O linker; no download')
    args = parser.parse_args()
    print(json.dumps(report_toolchain(invocation_path(args.clang_dir), invocation_path(args.wrapper) if args.wrapper else None,
                                     args.alternate_linker), indent=2))
