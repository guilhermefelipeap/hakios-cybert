"""Read-only inventory of CDHash membership in local IPSW trustcache files.

An entry match is not signature or Image4 trust-chain verification.
"""
import argparse
import hashlib
import json
import struct
import uuid
import zipfile
from pathlib import Path

from inspect_ios27_job_signature import CODEDIR, HASHES, inspect_codedirectory, parse_superblob


def tlv(data, pos, tag):
    if pos + 2 > len(data) or data[pos] != tag:
        raise ValueError(f'Expected DER tag 0x{tag:02x} at {pos}')
    length = data[pos + 1]
    pos += 2
    if length & 128:
        n = length & 127
        if not 1 <= n <= 4 or pos + n > len(data) or data[pos] == 0:
            raise ValueError('Invalid DER length')
        length = int.from_bytes(data[pos:pos+n], 'big')
        if length < 128:
            raise ValueError('Noncanonical DER length')
        pos += n
    if pos + length > len(data):
        raise ValueError('Truncated DER value')
    return data[pos:pos+length], pos+length


def parse_trustcache(data):
    seq, end = tlv(data, 0, 0x30)
    if end != len(data):
        raise ValueError('Trailing data after IM4P')
    magic, pos = tlv(seq, 0, 0x16)
    kind, pos = tlv(seq, pos, 0x16)
    _, pos = tlv(seq, pos, 0x16)
    payload, pos = tlv(seq, pos, 0x04)
    if magic != b'IM4P' or kind not in (b'trst', b'trca', b'trcs', b'rtsc') or pos != len(seq):
        raise ValueError('Unsupported IM4P trustcache envelope')
    if len(payload) < 24:
        raise ValueError('Truncated trustcache header')
    version, ident, count = struct.unpack_from('<I16sI', payload)
    width = {1: 22, 2: 24}.get(version)
    if width is None or len(payload) != 24 + width * count:
        raise ValueError('Unsupported trustcache version or record geometry')
    entries = [(payload[i:i+20], payload[i+20])
               for i in range(24, len(payload), width)]
    return {'image4_type': kind.decode('ascii'), 'version': version, 'uuid': str(uuid.UUID(bytes=ident)), 'entries': count,
            'record_bytes': width}, entries


def code_identities(signature, content):
    _, entries = parse_superblob(signature)
    out = []
    for slot, _, magic, blob in entries:
        if magic != CODEDIR:
            continue
        meta = inspect_codedirectory(blob, content)
        typ = meta['hash_type']
        if typ not in HASHES or meta['hash_size'] != HASHES[typ][1]:
            raise ValueError('Unsupported CodeDirectory hash type or size')
        digest = hashlib.new(HASHES[typ][0], blob).digest()[:20]
        out.append({'slot': slot, 'cdhash': digest.hex(), 'hash_type': typ,
                    'page_hashes_match': meta['page_hashes_match'],
                    'covers_entire_file': meta['covers_entire_file']})
    if not out:
        raise ValueError('No CodeDirectory found')
    return out


def audit(ipsw, identities):
    records = []
    with zipfile.ZipFile(ipsw) as archive:
        for member in archive.infolist():
            if not member.filename.endswith('.trustcache'):
                continue
            record = {'path': member.filename}
            try:
                if member.file_size > 32 * 1024 * 1024:
                    raise ValueError('Trustcache exceeds inspection bound')
                meta, entries = parse_trustcache(archive.read(member))
                record.update(meta, matches=[])
                for identity in identities:
                    target = (bytes.fromhex(identity['cdhash']), identity['hash_type'])
                    if target in entries:
                        record['matches'].append(identity['cdhash'])
            except ValueError as exc:
                record['error'] = str(exc)
            records.append(record)
    return {'code_directories': identities, 'archives': records,
            'all_discovered_caches_parsed': bool(records) and all('error' not in r for r in records),
            'signature_verified': False, 'trust_chain_verified': False,
            'scope': 'Exact CDHash and hash-type membership only; no authorization decision'}


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('ipsw', type=Path)
    cli.add_argument('signature', type=Path)
    cli.add_argument('content', type=Path)
    args = cli.parse_args()
    identities = code_identities(args.signature.read_bytes(), args.content.read_bytes())
    print(json.dumps(audit(args.ipsw, identities), indent=2))
