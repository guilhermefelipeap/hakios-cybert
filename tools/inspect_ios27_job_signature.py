"""Inspect the original job-cache superblob and compare CodeDirectory page hashes.

This is data-integrity evidence only: no signature trust decision, AMFI
emulation, code signing, modification, or installation.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

CODEDIR = 0xFADE0C02
SUPERBLOBS = (0xFADE0CC0, 0xFADE0CC1)
HASHES = {1: ('sha1', 20), 2: ('sha256', 32), 3: ('sha256', 20), 4: ('sha384', 48)}


def parse_superblob(data):
    if len(data) < 12:
        raise ValueError('Truncated signature superblob')
    magic, length, count = struct.unpack_from('>III', data)
    if magic not in SUPERBLOBS or length != len(data) or count > (length-12)//8:
        raise ValueError('Invalid signature superblob header')
    start = 12+8*count
    entries, spans, slots = [], [], set()
    for idx in range(count):
        slot, offset = struct.unpack_from('>II', data, 12+8*idx)
        if slot in slots or offset < start or offset > length-8:
            raise ValueError('Duplicate slot or invalid signature blob offset')
        slots.add(slot)
        kind, size = struct.unpack_from('>II', data, offset)
        if size < 8 or size > length-offset:
            raise ValueError('Invalid signature child length')
        spans.append((offset, offset+size))
        entries.append((slot, offset, kind, data[offset:offset+size]))
    spans.sort()
    if any(a[1] > b[0] for a, b in zip(spans, spans[1:])):
        raise ValueError('Overlapping signature children')
    return magic, entries


def inspect_codedirectory(blob, content):
    if len(blob) < 44:
        raise ValueError('Truncated CodeDirectory')
    magic, length, version, flags, hash_off, ident_off, nspecial, ncode, limit32 = struct.unpack_from('>9I', blob)
    hsize, htype, platform, page_log = struct.unpack_from('>4B', blob, 36)
    if magic != CODEDIR or length != len(blob):
        raise ValueError('Invalid CodeDirectory')
    scatter = 0
    if version >= 0x20100:
        if length < 48:
            raise ValueError('Truncated scatter field')
        scatter = struct.unpack_from('>I', blob, 44)[0]
    limit = limit32
    if version >= 0x20300:
        if length < 64:
            raise ValueError('Truncated 64-bit code limit')
        limit64 = struct.unpack_from('>Q', blob, 56)[0]
        if limit32 == 0xffffffff and limit64:
            limit = limit64
    result = {'version': f'0x{version:x}', 'flags': f'0x{flags:x}', 'hash_type': htype,
              'hash_size': hsize, 'code_slots': ncode, 'special_slots': nspecial,
              'code_limit': limit, 'page_log2': page_log, 'scatter_offset': scatter,
              'covers_entire_file': limit == len(content), 'page_hashes_match': None}
    header_size = 44
    for min_version, required in ((0x20100,48),(0x20200,52),(0x20300,64),(0x20400,88),(0x20500,96),(0x20600,108)):
        if version >= min_version:
            header_size = required
    if length < header_size or not hsize or hash_off < header_size or hash_off - nspecial*hsize < header_size or hash_off+ncode*hsize > length:
        raise ValueError('Invalid CodeDirectory hash bounds')
    if ident_off < header_size or ident_off >= hash_off-nspecial*hsize or b'\0' not in blob[ident_off:hash_off-nspecial*hsize]:
        raise ValueError('Invalid CodeDirectory identifier')
    if htype not in HASHES or hsize != HASHES[htype][1] or scatter or page_log > 30 or not limit or limit > len(content):
        result['comparison_note'] = 'Unsupported hash/layout or code limit; no page comparison attempted'
        return result
    page_size = (1 << page_log) if page_log else limit
    if ncode != (limit+page_size-1)//page_size:
        result['comparison_note'] = 'Unexpected code-slot count for contiguous pages'
        return result
    algo = HASHES[htype][0]
    matches = 0
    for i in range(ncode):
        actual = hashlib.new(algo, content[i*page_size:min((i+1)*page_size,limit)]).digest()[:hsize]
        expected = blob[hash_off+i*hsize:hash_off+(i+1)*hsize]
        matches += actual == expected
    result.update(page_size=page_size, matching_pages=matches, page_hashes_match=matches == ncode)
    return result


def inspect_signature(data, content):
    magic, entries = parse_superblob(data)
    out = []
    for slot, offset, kind, blob in entries:
        record = {'slot': f'0x{slot:x}', 'offset': offset, 'magic': f'0x{kind:08x}', 'bytes': len(blob)}
        if kind == CODEDIR:
            record['code_directory'] = inspect_codedirectory(blob, content)
        out.append(record)
    return {'superblob_magic': f'0x{magic:08x}', 'bytes': len(data), 'entries': out,
            'signature_verified': False, 'trust_chain_verified': False,
            'scope': 'CodeDirectory metadata and content hash comparison only'}


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('signature', type=Path)
    parser.add_argument('content', type=Path)
    args = parser.parse_args()
    print(json.dumps(inspect_signature(args.signature.read_bytes(), args.content.read_bytes()), indent=2))
