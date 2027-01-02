"""Copy a bounded set of the local adapted XNU sources into the project.

For review from Windows when WSL is unavailable to the assistant. No IPSW,
kernel binary, .git, device data, key material, or build products copied.
Source and reference kernel remain unchanged. New destination only.
"""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import tempfile


TOP_LEVEL = ('osfmk/arm', 'osfmk/arm64', 'osfmk/mach/arm', 'pexpert/pexpert/arm64')
RECURSIVE = ('osfmk/arm/pmap', 'osfmk/arm64/pmap')
EXPLICIT = ('osfmk/vm/vm_map.c', 'osfmk/vm/vm_map.h', 'osfmk/vm/vm_kern.c',
            'osfmk/conf/MASTER.arm64', 'osfmk/conf/files.arm64', 'BUILD/obj/hakios-arch')
SUFFIXES = {'.c', '.cpp', '.h', '.s', '.inc'}
REQUIRED = ('osfmk/arm/pmap/pmap.c', 'osfmk/arm64/proc_reg.h',
            'osfmk/arm64/arm_vm_init.c', 'osfmk/arm64/locore.s', 'osfmk/arm64/start.s',
            'pexpert/pexpert/arm64/BCM2837.h')
MAX_TOTAL = 32 * 1024 * 1024


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1024*1024), b''):
            h.update(block)
    return h.hexdigest()


def select(root):
    paths = set()
    for directory in TOP_LEVEL:
        paths.update(p for p in (root/directory).glob('*') if p.suffix.lower() in SUFFIXES)
    for directory in RECURSIVE:
        paths.update(p for p in (root/directory).rglob('*') if p.suffix.lower() in SUFFIXES)
    paths.update(root/p for p in EXPLICIT if (root/p).is_file())
    return sorted(p for p in paths if p.is_file() and not p.is_symlink()
                  and p.resolve().is_relative_to(root) and 'sptm' not in p.relative_to(root).parts)


def export(root, parent):
    root = root.resolve(strict=True)
    parent = parent.resolve(strict=True)
    paths = select(root)
    names = {p.relative_to(root).as_posix() for p in paths}
    if missing := set(REQUIRED)-names:
        raise ValueError(f'Missing expected XNU sources: {sorted(missing)}')
    if sum(p.stat().st_size for p in paths) > MAX_TOTAL:
        raise ValueError('Selected source total exceeds 32 MiB review limit')
    kernel = root/'BUILD/obj/mach.development.bcm2837'
    if not kernel.is_file():
        raise ValueError('Missing reference kernel')
    baseline = digest(kernel)
    out = Path(tempfile.mkdtemp(prefix='va-source-review-', dir=parent))
    records = []
    for src in paths:
        relative = src.relative_to(root)
        dest = out/relative
        dest.parent.mkdir(parents=True, exist_ok=True)
        before = digest(src)
        shutil.copyfile(src, dest)
        if digest(dest) != before or digest(src) != before:
            raise ValueError(f'Source changed while copying: {relative}')
        records.append({'path': relative.as_posix(), 'bytes': dest.stat().st_size, 'sha256': before})
    if digest(kernel) != baseline:
        raise ValueError('Reference kernel changed during export')
    manifest = {'reference_kernel_sha256': baseline, 'files': records,
                'scope': 'Review copies of selected adapted XNU source; no build or device changes'}
    (out/'source-review.json').write_text(json.dumps(manifest, indent=2)+'\n')
    return out, len(records), sum(r['bytes'] for r in records), baseline


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('xnu_source', type=Path)
    p.add_argument('project_directory', type=Path)
    args = p.parse_args()
    out, count, size, sha = export(args.xnu_source, args.project_directory)
    print(json.dumps({'review_directory': str(out), 'source_files': count, 'bytes': size,
                      'reference_kernel_sha256': sha}, indent=2))


if __name__ == '__main__':
    main()
