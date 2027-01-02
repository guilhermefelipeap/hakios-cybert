"""Inspect local recovery images without accessing any device."""
import argparse
import hashlib
import json
from pathlib import Path
import struct


def inspect(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        header = f.read(256)
        h.update(header)
        for chunk in iter(lambda: f.read(1024 * 1024), b''):
            h.update(chunk)
    result = {'name': path.name, 'bytes': path.stat().st_size, 'sha256': h.hexdigest()}
    if header[:8] == b'ANDROID!' and len(header) >= 44:
        result['format'] = 'Android boot'
        result['header_version'] = struct.unpack_from('<I', header, 40)[0]
    elif header[:4] == b'AVB0' and len(header) >= 124:
        flags = struct.unpack_from('>I', header, 120)[0]
        result.update(format='AVB vbmeta', flags=flags,
                      has_disable_flags=bool(flags & 3))
    else:
        result['format'] = 'unknown'
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('images', nargs='+', type=Path)
    args = parser.parse_args()
    try:
        print(json.dumps([inspect(p) for p in args.images], indent=2))
    except OSError as exc:
        parser.error(str(exc))


if __name__ == '__main__':
    main()
