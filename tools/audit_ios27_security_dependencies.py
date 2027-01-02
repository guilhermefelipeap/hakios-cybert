"""Inventory declared security KEXT dependencies in local kernel metadata.

Read only. Does not extract executable code, register services, load KEXTs,
change signatures, or make any trust or ABI compatibility decision.
"""
import argparse
import json
import plistlib
import struct
from pathlib import Path
from xml.parsers.expat import ExpatError

from audit_ios27_kernel_abi import compare, macho_metadata, SECURITY_NAMES


class PrelinkSectionBoundsError(ValueError):
    pass


def prelink_section(data):
    macho_metadata(data)
    _, _, _, _, count, size, _, _ = struct.unpack_from('<8I', data)
    pos = 32
    matches = []
    for _ in range(count):
        cmd, length = struct.unpack_from('<II', data, pos)
        if cmd == 0x19:
            segment = data[pos+8:pos+24].split(b'\0', 1)[0]
            nsects = struct.unpack_from('<I', data, pos+64)[0]
            for i in range(nsects):
                at = pos + 72 + 80*i
                section = data[at:at+16].split(b'\0', 1)[0]
                if segment == b'__PRELINK_INFO' and section == b'__info':
                    length64, offset = struct.unpack_from('<QI', data, at+40)
                    section_type = struct.unpack_from('<I', data, at+64)[0] & 0xff
                    if length64 == 0:
                        matches.append(b'')
                    elif section_type in (0x01, 0x0c, 0x12):
                        # Zero-fill sections have no file-backed contents.
                        matches.append(b'')
                    elif offset < 32 + size or length64 > 32*1024*1024 or offset + length64 > len(data):
                        raise PrelinkSectionBoundsError(
                            f'Nonempty section cannot be read safely: offset={offset}, '
                            f'length={length64}, file_bytes={len(data)}')
                    else:
                        matches.append(data[offset:offset+length64])
        pos += length
    if pos != 32 + size or len(matches) > 1:
        raise ValueError('Ambiguous load commands or prelink metadata')
    return matches[0] if matches else None


def dependencies(data):
    try:
        raw = prelink_section(data)
    except PrelinkSectionBoundsError as exc:
        # Preserve the independent stock inventory, without trusting or
        # attempting to read an invalid optional metadata section.
        return {'status': 'invalid_or_unsupported_section_bounds',
                'diagnostic': str(exc), 'security_records': []}
    if raw is None:
        return {'status': 'metadata_section_absent', 'security_records': []}
    if not raw:
        return {'status': 'metadata_section_empty_or_not_file_backed', 'security_records': []}
    if raw.startswith(b'bplist00'):
        payload = raw
    else:
        start = raw.find(b'<?xml')
        if start < 0:
            start = raw.find(b'<plist')
        end = raw.find(b'</plist>', start) if start >= 0 else -1
        if end < 0:
            return {'status': 'unrecognized_metadata_encoding', 'security_records': []}
        payload = raw[start:end+8]
    try:
        root = plistlib.loads(payload)
    except (ValueError, plistlib.InvalidFileException, TypeError, OverflowError, ExpatError):
        return {'status': 'metadata_parse_failed', 'security_records': []}
    records = root.get('_PrelinkInfoDictionary') if isinstance(root, dict) else None
    if not isinstance(records, list):
        return {'status': 'dependency_records_absent', 'security_records': []}
    by_id = {}
    for record in records:
        if not isinstance(record, dict):
            continue
        ident = record.get('CFBundleIdentifier')
        if isinstance(ident, str):
            if ident in by_id:
                raise ValueError('Duplicate bundle identifier in prelink metadata')
            by_id[ident] = record
    selected = []
    for ident, record in sorted(by_id.items()):
        if not any(name.lower() in ident.lower() for name in SECURITY_NAMES):
            continue
        libs = record.get('OSBundleLibraries')
        entries = []
        if isinstance(libs, dict):
            for name, version in sorted(libs.items()):
                if not isinstance(name, str) or not isinstance(version, str):
                    continue
                candidate = by_id.get(name, {})
                entries.append({'bundle': name, 'required_version': version,
                                'stock_metadata_record_present': name in by_id,
                                'stock_declared_version': candidate.get('CFBundleVersion')})
        selected.append({'bundle': ident, 'version': record.get('CFBundleVersion'),
                         'dependency_dictionary_present': isinstance(libs, dict),
                         'declared_dependencies': entries})
    return {'status': 'parsed', 'bundle_records': len(by_id), 'security_records': selected}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('stock', type=Path)
    ap.add_argument('adapted', type=Path)
    args = ap.parse_args()
    for path in (args.stock, args.adapted):
        if path.stat().st_size > 256*1024*1024:
            ap.error('Kernel exceeds audit size bound')
    stock, adapted = args.stock.read_bytes(), args.adapted.read_bytes()
    print(json.dumps({'abi_inventory': compare(stock, adapted),
                      'stock_prelink_dependencies': dependencies(stock),
                      'adapted_prelink_dependencies': dependencies(adapted),
                      'security_service_compatible': False,
                      'signature_verified': False,
                      'scope': 'Declared bundle metadata only; absence does not prove no dependency. No KEXT execution or trust decision.'}, indent=2))


if __name__ == '__main__':
    main()
