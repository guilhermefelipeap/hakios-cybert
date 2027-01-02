"""Read raw APFS container topology using the bundled read-only APFS reader.

Checks metadata, never writes images, mounts volumes, creates roles or verifies
the Apple boot trust chain. A volume name alone is not a role or a valid seal.
"""
import argparse
import importlib.util
import json
import struct
from pathlib import Path

READER = Path(__file__).resolve().parents[2] / 'upstream/hakios-xnu-kernel/tools/apfs/apfs.py'
# Values from the local upstream fs/apfs/apfs_format.h.
REQUIRED = {'System': 0x0001, 'Preboot': 0x0010, 'Data': 0x0040}


def detect_image_format(path):
    """Identify a raw NXSB or UDIF trailer without trusting the extension."""
    path = Path(path).resolve(strict=True)
    if not path.is_file():
        raise ValueError('Expected a local regular image')
    size = path.stat().st_size
    with path.open('rb') as stream:
        header = stream.read(48)
        if header[32:36] == b'NXSB':
            if len(header) != 48:
                raise ValueError('Truncated NXSB header')
            block, count = struct.unpack_from('<IQ', header, 36)
            if block not in (4096, 8192, 16384, 32768, 65536) or not count or count*block != size:
                raise ValueError('Raw APFS geometry mismatch')
            return 'raw-apfs'
        if size >= 512:
            stream.seek(-512, 2)
            if stream.read(4) == b'koly':
                return 'udif-candidate'
    raise ValueError('Unrecognized image format: neither raw NXSB nor UDIF trailer')


class ReadOnlyRaw:
    def __init__(self, stream, path):
        self.stream = stream
        self.path = str(path)
        self.size = path.stat().st_size

    def read(self, offset, length):
        if offset < 0 or length < 0 or offset > self.size or length > self.size-offset:
            raise ValueError('APFS read outside image')
        self.stream.seek(offset)
        return self.stream.read(length)

    def close(self):
        pass  # stream lifetime is managed by audit_image


def classify(volumes, expected, checksums, bad):
    complete = len(volumes) == expected and expected > 0 and checksums > 0 and bad == 0
    present = {name: any(v['role'] == role for v in volumes) for name, role in REQUIRED.items()}
    sealed = any(v['role'] == REQUIRED['System'] and v['sealed_flag'] for v in volumes)
    return {'metadata_inventory_complete': complete, 'required_role_presence': present,
            'system_sealed_flag_present': sealed,
            'role_topology_candidate': complete and all(present.values()),
            'full_filesystem_integrity_verified': False, 'system_seal_verified': False,
            'trust_chain_verified': False, 'device_installation_ready': False}


def audit_image(path, reader_path=READER):
    path = Path(path).resolve(strict=True)
    if not path.is_file():
        raise ValueError('Expected a local regular APFS image')
    with path.open('rb') as stream:
        raw = ReadOnlyRaw(stream, path)
        header = raw.read(0, 48)
        if header[32:36] != b'NXSB':
            raise ValueError('Expected raw APFS container; no encrypted or compressed images')
        block_size, count = struct.unpack_from('<IQ', header, 36)
        if block_size not in (4096, 8192, 16384, 32768, 65536) or count * block_size != raw.size:
            raise ValueError('Raw APFS geometry mismatch')
        reader_path = Path(reader_path).resolve(strict=True)
        spec = importlib.util.spec_from_file_location('cybert_readonly_apfs', reader_path)
        reader = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(reader)
        # Adapt the local reader's POSIX pread to a private read-only stream.
        # No modification of upstream files or process-global os functions.
        reader.open_image = lambda _: raw
        container = reader.Container(str(path))
        expected = sum(bool(oid) for oid in container.nx['fs_oid'])
        volumes = [{'index': v.index, 'name': v.volname, 'role': v.role,
                    'role_hex': f'0x{v.role:04x}', 'sealed_flag': v.sealed,
                    'snapshot_count': v.num_snapshots, 'files': v.num_files,
                    'directories': v.num_directories} for v in container.volumes()]
        checksums, bad = container.blocks.cksum_checked, container.blocks.cksum_bad
        return {'image': path.name, 'bytes': raw.size, 'block_size': block_size,
                'expected_volume_records': expected, 'volumes': volumes,
                'metadata_checksums_checked': checksums, 'bad_metadata_checksums': bad,
                **classify(volumes, expected, checksums, bad),
                'scope': 'Container and volume metadata only; no tree census, volume group validation, seal authentication or boot approval'}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('system', type=Path)
    ap.add_argument('bootstrap', type=Path, nargs='?')
    ap.add_argument('--reader', type=Path, default=READER, help='Path to the trusted upstream tools/apfs/apfs.py reader')
    args = ap.parse_args()
    system = audit_image(args.system, args.reader)
    result = {'system_candidate': system, 'bootstrap': audit_image(args.bootstrap, args.reader) if args.bootstrap else None,
              'device_installation_ready': False,
              'scope': 'Separate containers; bootstrap roles cannot satisfy missing System-container roles'}
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
