"""Add local IPSW filesystem utilities to a new experimental APFS tree.

Keep actual paths and use the existing arm64e compatibility builder. Never
manufacture a successful fsck or modify the source tree.
"""
import importlib.util
import os
import re
import sys
from pathlib import Path


def main():
    tree, work, builder, pacstrip = map(Path, sys.argv[1:])
    root = tree / 'rootfs'
    roots = [(root, Path('.')), (tree / 'cryptex/os', Path('System/Cryptexes/OS'))]
    os.environ.update(IOS=str(tree), WORK=str(work), PACSTRIP=str(pacstrip))
    spec = importlib.util.spec_from_file_location('mkimage', builder)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    candidates = {}
    names = re.compile(r'fsck|mount|apfs', re.I)
    # Paths embedded in the real launchd binary are evidence, not guesses.
    launchd = (root / 'sbin/launchd').read_bytes()
    refs = sorted(set(p.decode('ascii') for p in re.findall(
        rb'/(?:sbin|usr/sbin|usr/libexec|System/Library/Filesystems)/[A-Za-z0-9_./-]+', launchd)
        if names.search(p.decode('ascii'))))
    for ref in refs:
        print('launchd storage path reference:', ref)
    for srcroot, prefix in roots:
        for dirname in ('sbin', 'usr/sbin', 'usr/libexec', 'System/Library/Filesystems'):
            directory = srcroot / dirname
            if not directory.is_dir() or directory.is_symlink():
                continue
            for current, dirs, files in os.walk(directory, followlinks=False):
                for name in files + [d for d in dirs if (Path(current)/d).is_symlink()]:
                    source = Path(current)/name
                    rel = source.relative_to(srcroot)
                    parts = rel.parts
                    apfs_bundle = dirname == 'System/Library/Filesystems' and any('apfs.fs' == p.lower() for p in parts)
                    if names.search(name) or apfs_bundle or ('/' + rel.as_posix()) in refs:
                        candidates[prefix / rel] = (source, srcroot, prefix)
                if dirname != 'System/Library/Filesystems':
                    dirs[:] = []  # utility directories: only their direct members

    def safe_dest(rel):
        if rel.is_absolute() or '..' in rel.parts:
            raise ValueError(f'Invalid guest path: {rel}')
        dst = work/rel
        if any(p.is_symlink() for p in dst.parents if p != work and work in p.parents):
            raise ValueError(f'Destination has a symlink parent: {rel}')
        return dst

    # Follow original guest symlink targets only inside the provided sources.
    # Links remain links in the output, rather than becoming duplicate binaries.
    import posixpath
    pending = list(candidates)
    for rel in pending:
        source, srcroot, prefix = candidates[rel]
        if not source.is_symlink():
            continue
        target = os.readlink(source)
        if target.startswith(str(srcroot) + '/'):
            target = '/' + (prefix / Path(target).relative_to(srcroot)).as_posix()
        guest = Path(posixpath.normpath('/' + str(rel.parent) + '/' + target if not target.startswith('/') else target).lstrip('/'))
        safe_dest(guest)
        if guest in candidates or (work/guest).exists():
            continue
        for sr, pr in reversed(roots):
            try:
                sub = guest.relative_to(pr)
            except ValueError:
                continue
            candidate = sr/sub
            if candidate.is_file() or candidate.is_symlink():
                if not candidate.is_symlink() and not candidate.resolve().is_relative_to(tree):
                    raise ValueError(f'Source outside prepared tree: {candidate}')
                candidates[guest] = (candidate, sr, pr)
                pending.append(guest)
                break
    regular = [(rel, source) for rel, (source, _, _) in candidates.items() if source.is_file() and not source.is_symlink()]
    total = sum(p.stat().st_size for _, p in regular)
    if not any('fsck' in rel.name.lower() for rel, _ in regular):
        raise SystemExit('No real fsck executable candidate found in the extracted tree. Inspect the storage path references.')
    if total > 192 << 20:
        raise SystemExit(f'Storage tool expansion exceeds the 192 MiB budget: {total} bytes')
    print(f'Storage candidate files: {len(regular)}, {total} bytes before compression')
    for rel, source in sorted(regular):
        if not source.resolve().is_relative_to(tree):
            raise ValueError(f'Source outside prepared tree: {source}')
        dst = safe_dest(rel)
        if os.path.lexists(dst):
            continue  # never replace existing working files
        result = module.place((str(rel), str(source)))
        print(f'Added /{rel}: {source.stat().st_size} bytes, arm64e rewrite={bool(result)}')
    for rel, (source, srcroot, prefix) in sorted(candidates.items()):
        if not source.is_symlink():
            continue
        dst = safe_dest(rel)
        if os.path.lexists(dst):
            continue
        target = os.readlink(source)
        if target.startswith(str(srcroot) + '/'):
            target = '/' + (prefix / Path(target).relative_to(srcroot)).as_posix()
        # Never reproduce a host-absolute path outside the local firmware tree.
        if target.startswith(('/home/', '/mnt/', '/tmp/')):
            raise ValueError(f'Unexpected host path in symlink: {source}')
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.symlink_to(target)
        print(f'Added link /{rel} -> {target}')
    print('Storage utilities staged; no filesystem check or boot task has yet run.')


if __name__ == '__main__':
    main()
