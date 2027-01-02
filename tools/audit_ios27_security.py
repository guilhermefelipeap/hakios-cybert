"""Read-only inventory of local iOS security artifacts for the AMFI blocker.

Does not extract or load code, register an IOKit service, change a trust
decision, verify signatures, or access a connected device.
"""
import argparse
import hashlib
import json
import plistlib
import struct
import zipfile
from pathlib import Path

CACHE_ARTIFACTS = ('usr/libexec/launchd_cache_loader', 'System/Library/xpc/launchd.plist',
                   'System/Library/xpc/launchd.plist.sig')
SECURITY_NAMES = ('amfi', 'applemobilefileintegrity', 'appleimage4', 'trustcache')
CS_BLOB_MAGIC = {0xFADE0C02: 'CodeDirectory', 0xFADE0CC0: 'embedded signature',
                 0xFADE0CC1: 'detached signature', 0xFADE0B01: 'blob wrapper'}


def file_hash(path):
    with path.open('rb') as f:
        return hashlib.file_digest(f, 'sha256').hexdigest()


def confined_regular(base, path):
    return path.is_file() and not path.is_symlink() and path.resolve().is_relative_to(base)


def compare_files(root, image):
    records = []
    for rel in CACHE_ARTIFACTS:
        source, staged = root/rel, image/rel
        src_ok = confined_regular(root, source)
        dst_ok = confined_regular(image, staged)
        a = file_hash(source) if src_ok else None
        b = file_hash(staged) if dst_ok else None
        records.append({'path': rel, 'source_present': src_ok, 'staged_present': dst_ok,
                        'source_sha256': a, 'staged_sha256': b,
                        'byte_identical': a is not None and a == b})
    return records


def signature_envelope(data):
    # Report only structural hints; do not mistake DER, IMG4, or a CMS OID
    # for a verified signature or trusted signer.
    envelope = {'bytes': len(data), 'der_sequence_size_matches': False,
                'cms_signed_data_oid_present': False, 'image4_marker_present': False,
                'header_hex': data[:32].hex(), 'code_signing_blob': None,
                'binary_plist_header': data.startswith(b'bplist00'),
                'signature_verified': False}
    if len(data) >= 8:
        magic, length = struct.unpack_from('>II', data)
        if magic in CS_BLOB_MAGIC:
            envelope['code_signing_blob'] = {'kind': CS_BLOB_MAGIC[magic],
                                            'declared_length': length,
                                            'length_matches_file': length == len(data)}
    if len(data) >= 2 and data[0] == 0x30:
        length = data[1]
        header = 2
        if length & 0x80:
            n = length & 0x7f
            if 0 < n <= 8 and len(data) >= 2+n:
                length = int.from_bytes(data[2:2+n], 'big')
                header += n
            else:
                length = -1
        envelope['der_sequence_size_matches'] = header + length == len(data)
    envelope['cms_signed_data_oid_present'] = bytes.fromhex('06092a864886f70d010702') in data
    envelope['image4_marker_present'] = any(tag in data for tag in (b'IMG4', b'IM4M', b'IM4P'))
    return envelope


def original_candidates(root):
    results = []
    for rel in ('usr/libexec', 'usr/sbin', 'System/Library/Extensions',
                'System/Library/PrivateFrameworks', 'System/Library/Security'):
        directory = root/rel
        if not directory.is_dir() or directory.is_symlink() or not directory.resolve().is_relative_to(root):
            continue
        for entry in sorted(directory.iterdir()):
            if not any(name in entry.name.lower() for name in SECURITY_NAMES):
                continue
            if confined_regular(root, entry):
                results.append({'path': entry.relative_to(root).as_posix(), 'kind': 'file',
                                'bytes': entry.stat().st_size})
            elif entry.is_dir() and not entry.is_symlink() and entry.resolve().is_relative_to(root):
                results.append({'path': entry.relative_to(root).as_posix(), 'kind': 'directory'})
    return results


def ipsw_inventory(archive):
    with zipfile.ZipFile(archive) as z:
        return [{'path': i.filename, 'bytes': i.file_size} for i in z.infolist()
                if not i.is_dir() and any(term in i.filename.lower() for term in (*SECURITY_NAMES, 'kernelcache'))]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rootfs', type=Path)
    parser.add_argument('image_tree', type=Path)
    parser.add_argument('ipsw', type=Path)
    args = parser.parse_args()
    root, image = args.rootfs.resolve(), args.image_tree.resolve()
    if not root.is_dir() or not image.is_dir() or root == image:
        parser.error('Expected separate source and experimental tree directories')
    copies = compare_files(root, image)
    sig = root/CACHE_ARTIFACTS[2]
    cache = root/CACHE_ARTIFACTS[1]
    summary = None
    if confined_regular(root, cache):
        with cache.open('rb') as f:
            data = plistlib.load(f)
        if isinstance(data, dict) and isinstance(data.get('LaunchDaemons'), dict):
            summary = len(data['LaunchDaemons'])
    report = {'copies': copies,
              'launchd_job_records': summary,
              'signature_envelope': signature_envelope(sig.read_bytes()) if confined_regular(root, sig) else None,
              'original_security_candidates': original_candidates(root),
              'ipsw_security_archive_members': ipsw_inventory(args.ipsw),
              'scope': 'inventory only; AMFI IOKit service and trust-chain verification not implemented or verified'}
    print(json.dumps(report, indent=2))
    if not all(r['byte_identical'] for r in copies):
        raise SystemExit('One or more cache artifacts differ or are missing; do not continue boot testing with this tree.')


if __name__ == '__main__':
    main()
