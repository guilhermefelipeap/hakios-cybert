"""Synthetic compile-only check of native pointer authentication qualifiers."""
import argparse
import json
import os
import tempfile
from pathlib import Path

from probe_arm64e_toolchain import invocation_path, object_metadata, run_command


SOURCE = r'''
#include <ptrauth.h>
#if !__has_feature(ptrauth_qualifier)
#error Native pointer authentication qualifiers unavailable
#endif
typedef int (*callback_t)(int);
static int target(int value) { return value + 1; }
callback_t __ptrauth(ptrauth_key_function_pointer, 1, 1234)
    volatile fixture_callback = target;
struct descriptor {
    void * __ptrauth(ptrauth_key_process_independent_data, 1, 1234) address;
    unsigned long long metadata;
};
_Static_assert(sizeof(struct descriptor) == 16, "unexpected descriptor size");
_Static_assert(__builtin_offsetof(struct descriptor, metadata) == 8,
               "unexpected descriptor field offset");
int entry(void) { return fixture_callback(41); }
'''


def probe(clang_dir, wrapper=None):
    env = dict(os.environ, XNU_CLANG_DIR=str(clang_dir))
    env.pop('XNU_KERNEL_BUILD', None)
    env.pop('XNU_CPU_FLAGS', None)
    flags = ['-fptrauth-intrinsics', '-fptrauth-calls', '-fptrauth-returns',
             '-O2', '-ffreestanding', '-fno-stack-protector', '-Werror']
    clang = clang_dir / 'clang'
    modes = [('direct', clang, ['-target', 'arm64e-apple-ios16.5'])]
    if wrapper:
        modes.append(('wrapper-mkernel', wrapper, ['-arch', 'arm64e', '-mkernel']))
    result = {'compiler': run_command([clang, '--version'], env), 'experiments': []}
    with tempfile.TemporaryDirectory(prefix='cybert-ptrauth-qualifier-') as temp:
        src = Path(temp) / 'qualifier.c'
        src.write_text(SOURCE, encoding='ascii')
        for mode, compiler, target in modes:
            obj = Path(temp) / (mode + '.o')
            record = {'mode': mode, 'compile': run_command(
                [compiler, *target, *flags, '-c', src, '-o', obj], env)}
            if record['compile']['status'] == 0:
                try:
                    record['object'] = object_metadata(obj.read_bytes())
                    record['layout_assertions_passed'] = True
                except (ValueError, OSError) as exc:
                    record['object_error'] = str(exc)
            metadata = record.get('object', {})
            record['passed'] = (metadata.get('architecture') == 'ARM64e' and
                                metadata.get('authenticated_pointer_relocations', 0) > 0 and
                                record.get('layout_assertions_passed', False))
            result['experiments'].append(record)
    result['all_passed'] = all(r['passed'] for r in result['experiments'])
    result['scope'] = 'Synthetic compiler objects only; no kernel link, boot or security validation'
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--clang-dir', required=True, type=invocation_path)
    parser.add_argument('--wrapper', type=invocation_path)
    args = parser.parse_args()
    result = probe(args.clang_dir, args.wrapper)
    print(json.dumps(result, indent=2))
    return 0 if result['all_passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
