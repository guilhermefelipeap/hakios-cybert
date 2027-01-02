"""Stage an original executable for a missing launchd boot task, byte-for-byte.

Only local IPSW paths; never create a replacement task or rewrite Mach-O.
"""
import argparse
import hashlib
import os
import plistlib
import re
import shutil
import struct
from pathlib import Path

UTILITY_DIRS = ('sbin', 'usr/sbin', 'usr/bin', 'usr/libexec', 'bin')
PATH_RE = rb'/(?:sbin|usr/sbin|usr/bin|usr/libexec|bin)/[A-Za-z0-9_.-]+'


def normalized(name):
    return re.sub(r'[^a-z0-9]', '', name.lower())


def sha(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def original_executable(path):
    if not path.is_file() or path.is_symlink():
        return False
    with path.open('rb') as f:
        head = f.read(16)
    if len(head) < 16:
        return False
    magic, cpu, _, kind = struct.unpack('<4I', head)
    return magic == 0xFEEDFACF and cpu == 0x100000C and kind == 2


def find_task(root, task):
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,80}', task):
        raise ValueError('Expected a single boot task name')
    launchd = root/'sbin/launchd'
    if not original_executable(launchd):
        raise ValueError('Original launchd must be a regular ARM64 Mach-O executable')
    match = normalized(task)
    # An exact normalized basename match, not unrelated substring matches.
    refs = sorted({p.decode('ascii') for p in re.findall(PATH_RE, launchd.read_bytes())
                   if normalized(Path(p.decode('ascii')).name) == match})
    candidates = set()
    for directory in UTILITY_DIRS:
        parent = root/directory
        if not parent.is_dir() or parent.is_symlink() or not parent.resolve().is_relative_to(root):
            continue
        for path in parent.iterdir():
            if normalized(path.name) == match:
                candidates.add(path.relative_to(root))
    if refs:
        # A missing explicit path must not be replaced with a guessed alias.
        candidates = {Path(p.lstrip('/')) for p in refs}
    if not candidates:
        raise ValueError(f'No original path for {task}; inspect the firmware tree and launchd references')
    for rel in sorted(candidates):
        src = root/rel
        if not original_executable(src) or not src.resolve().is_relative_to(root):
            raise ValueError(f'Expected original regular ARM64 executable at {src}; inspect links or missing source')
    return sorted(candidates), refs


def copy_original_files(root, work, paths, budget):
    total = sum((root/p).stat().st_size for p in paths)
    if total > budget:
        raise ValueError(f'Original files exceed {budget >> 20} MiB expansion budget')
    for rel in paths:
        src, dst = root/rel, work/rel
        if rel.is_absolute() or '..' in rel.parts or src.is_symlink() or not src.is_file() or not src.resolve().is_relative_to(root):
            raise ValueError(f'Expected a confined regular source: {rel}')
        if any(p.is_symlink() for p in dst.parents if work in p.parents):
            raise ValueError(f'Destination has symbolic-link parent: {rel}')
        if os.path.lexists(dst):
            raise ValueError(f'Boot task already present: {rel}; investigate actual execution failure')
    for rel in paths:
        src, dst = root/rel, work/rel
        before = sha(src)
        dst.parent.mkdir(parents=True, exist_ok=True)
        # Exclusive destination: do not write through any inherited hard link.
        with src.open('rb') as inp, dst.open('xb') as out:
            shutil.copyfileobj(inp, out)
        shutil.copymode(src, dst)
        if sha(dst) != before or sha(src) != before:
            raise ValueError(f'Original file verification failed: {rel}')
        print(f'Added /{rel}: {dst.stat().st_size} bytes; SHA-256 {before}')
    return total


def job_cache_paths(root):
    """Select original launchd cache and any original named signature sidecars."""
    folder = root/'System/Library/xpc'
    cache = folder/'launchd.plist'
    if not cache.is_file() or cache.is_symlink() or not cache.resolve().is_relative_to(root):
        raise ValueError(f'Original launchd job cache not found as a regular file: {cache}')
    with cache.open('rb') as f:
        record = plistlib.load(f)
    if not isinstance(record, dict) or not isinstance(record.get('LaunchDaemons'), dict):
        raise ValueError('Original launchd.plist lacks expected LaunchDaemons dictionary')
    # Only copy local files associated by their original name; never synthesize a signature.
    sidecars = [p for p in sorted(folder.iterdir()) if p.name != cache.name and
                (p.name.startswith('launchd.plist.') or p.name in ('launchd.sig', 'launchd.im4m', 'launchd.signature'))]
    if any(not p.is_file() or p.is_symlink() or not p.resolve().is_relative_to(root) for p in sidecars):
        raise ValueError('Unexpected non-regular original job-cache sidecar')
    print(f'Original launchd cache: {len(record["LaunchDaemons"])} job records (not modified)')
    if sidecars:
        print('Original cache sidecars:', ', '.join(p.name for p in sidecars))
    else:
        print('No named signature sidecar found locally; no signature will be invented and no validation disabled.')
    return [p.relative_to(root) for p in (cache, *sidecars)]


def stage_task(root, work, task):
    root, work = root.resolve(), work.resolve()
    if root == work or root in work.parents or work in root.parents:
        raise ValueError('Source and experimental tree must be separate')
    paths, refs = find_task(root, task)
    for ref in refs:
        print('Original launchd path reference:', ref)
    cache_paths = job_cache_paths(root) if normalized(task) == 'launchdcacheloader' else []
    total = copy_original_files(root, work, paths, 32 << 20)
    print(f'{len(paths)} original executable(s) staged, {total} bytes. No boot task has run yet.')
    if cache_paths:
        cache_total = copy_original_files(root, work, cache_paths, 128 << 20)
        print(f'{len(cache_paths)} original job-cache file(s), {cache_total} bytes; no rewritten jobs, signature or verification setting.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rootfs', type=Path)
    parser.add_argument('work', type=Path)
    parser.add_argument('task')
    args = parser.parse_args()
    stage_task(args.rootfs, args.work, args.task)
