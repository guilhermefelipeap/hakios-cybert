"""Compare raw local trustcache members with BuildManifest-declared digests.

This is archive consistency only, never a signature or authorization check.
"""
import argparse
import hashlib
import json
import plistlib
import zipfile
from pathlib import Path


def audit(archive):
    infos = archive.infolist()
    members = {}
    for info in infos:
        if info.filename in members:
            raise ValueError(f'Duplicate archive member: {info.filename}')
        members[info.filename] = info

    def read_bounded(name, limit):
        info = members.get(name)
        if info is None or info.is_dir() or info.file_size > limit:
            raise ValueError(f'Missing or oversized archive member: {name}')
        return archive.read(info)

    manifest = plistlib.loads(read_bounded('BuildManifest.plist', 32*1024*1024))
    identities = []
    for identity in manifest['BuildIdentities']:
        selected = []
        for key, item in sorted(identity['Manifest'].items()):
            if 'trustcache' not in key.lower():
                continue
            path = item.get('Info', {}).get('Path')
            expected = item.get('Digest')
            if not isinstance(path, str) or not path.startswith('Firmware/') or not path.endswith('.trustcache'):
                raise ValueError(f'Unexpected trustcache path in {key}')
            if not isinstance(expected, bytes) or len(expected) not in (32, 48, 64):
                raise ValueError(f'Missing or unsupported digest in {key}')
            algo = {32: 'sha256', 48: 'sha384', 64: 'sha512'}[len(expected)]
            actual = hashlib.new(algo, read_bounded(path, 32*1024*1024)).digest()
            selected.append({'component': key, 'archive_member': path, 'digest_algorithm': algo,
                             'digest_matches': actual == expected, 'manifest_trusted_field': item.get('Trusted')})
        identities.append({'device_class': identity.get('Info', {}).get('DeviceClass'),
                           'variant': identity.get('Info', {}).get('Variant'), 'trustcaches': selected})
    records = [item for identity in identities for item in identity['trustcaches']]
    return {'product_version': manifest.get('ProductVersion'), 'build_version': manifest.get('ProductBuildVersion'),
            'identities': identities, 'digest_comparisons': len(records),
            'unique_trustcache_members': len({item['archive_member'] for item in records}),
            'all_listed_digests_match': bool(records) and all(item['digest_matches'] for item in records),
            'manifest_signature_verified': False, 'trust_chain_verified': False,
            'scope': 'Raw archive digest equality to local BuildManifest; no proof of Apple authorization or trust-chain validation'}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('ipsw', type=Path)
    args = parser.parse_args()
    with zipfile.ZipFile(args.ipsw) as archive:
        print(json.dumps(audit(archive), indent=2))
