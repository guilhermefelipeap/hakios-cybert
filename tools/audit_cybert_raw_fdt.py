"""Authorized read-only raw Android FDT memory audit; never save the raw blob.

This is not an LK handoff or physical RAM availability certification.
Only memory and reservation metadata are reported; no bootargs or identifiers.
"""
import argparse
import json
import struct
import subprocess

from audit_cybert_android_readiness import selected_device
from audit_cybert_live_memory import WINDOWS, parse_report


def audit(blob):
    if len(blob) < 40:
        raise ValueError('Truncated FDT')
    magic, total, so, st, ro, version, compat, _, sl, sz = struct.unpack_from('>10I', blob)
    if (magic != 0xd00dfeed or total != len(blob) or version != 17 or compat > 17
            or ro < 40 or ro % 8 or so % 4 or not ro < so <= st
            or so + sz > st or st + sl > total):
        raise ValueError('Invalid or unsupported FDT header/layout')
    reservations = []
    for pos in range(ro, so - 15, 16):
        a, n = struct.unpack_from('>QQ', blob, pos)
        if a == n == 0:
            break
        if not n or a + n > (1 << 64) - 4096:
            raise ValueError('Invalid header reservation')
        reservations.append((a & ~4095, (a+n+4095) & ~4095))
    else:
        raise ValueError('Missing reservation terminator')
    strings, data = blob[st:st+sl], blob[so:so+sz]
    props, stack = {}, []
    pos, ended, root_seen = 0, False, False

    def cstring(buf, offset):
        end = buf.find(b'\0', offset)
        if offset >= len(buf) or end < 0:
            raise ValueError('Invalid FDT string')
        return buf[offset:end].decode('ascii'), end+1

    def put(key, value):
        if key in props:
            raise ValueError('Duplicate memory property')
        props[key] = value

    while pos + 4 <= len(data):
        token, = struct.unpack_from('>I', data, pos)
        pos += 4
        if token == 1:
            name, pos = cstring(data, pos)
            pos = (pos+3) & ~3
            if not stack:
                if root_seen or name:
                    raise ValueError('Invalid root node')
                root_seen = True
            stack.append(name)
            if len(stack) == 3 and stack[1] == 'reserved-memory':
                put('node/'+name, b'')
        elif token == 2:
            if not stack:
                raise ValueError('Unbalanced FDT node')
            stack.pop()
        elif token == 3:
            if not stack or pos+8 > len(data):
                raise ValueError('Invalid FDT property')
            n, off = struct.unpack_from('>II', data, pos)
            pos += 8
            if pos+n > len(data):
                raise ValueError('Truncated FDT property')
            name, _ = cstring(strings, off)
            key = None
            if len(stack) == 1:
                key = {'#address-cells': 'root_addr', '#size-cells': 'root_size'}.get(name)
            elif len(stack) == 2:
                if stack[1] == 'reserved-memory':
                    key = {'#address-cells': 'reserved_addr', '#size-cells': 'reserved_size', 'ranges': 'reserved_ranges'}.get(name)
                elif name == 'reg' and (stack[1] == 'memory' or stack[1].startswith('memory@')):
                    key = 'memory/'+stack[1]
            elif len(stack) == 3 and stack[1] == 'reserved-memory' and name in ('reg', 'size', 'alignment', 'alloc-ranges', 'no-map', 'reusable'):
                key = name+'/'+stack[2]
            if key is not None:
                put(key, data[pos:pos+n])
            pos = (pos+n+3) & ~3
        elif token == 4:
            continue
        elif token == 9:
            if stack or not root_seen:
                raise ValueError('Invalid FDT end')
            ended = True
            break
        else:
            raise ValueError('Unknown FDT token')
    if not ended:
        raise ValueError('Missing FDT end token')
    report = parse_report('\n'.join(k+'|'+v.hex() for k,v in props.items()))
    for name, (a,b) in WINDOWS.items():
        report['loader_window_comparison'][name]['header_reservation_overlap_count'] = sum(a<y and x<b for x,y in reservations)
    count = report['fixed_reservation_count'] + len(reservations)
    report.update(raw_fdt_bytes=total, fdt_version=version,
                  fdt_memreserve_header_inspected=True,
                  header_reservation_count=len(reservations),
                  combined_reservation_records=count,
                  exceeds_current_parser_limit=count > 64,
                  unresolved_reservations=bool(report['dynamic_reservation_nodes'] or report['unknown_reservation_nodes']),
                  scope='Raw Android FDT memory metadata only; not LK handoff, physical availability or allocation approval')
    return report


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--adb', default='adb')
    ap.add_argument('--authorized-root-read', action='store_true', required=True)
    args = ap.parse_args()

    def run(*cmd):
        p = subprocess.run([args.adb, *cmd], capture_output=True, timeout=30)
        if p.returncode:
            raise RuntimeError('ADB read failed; raw output withheld')
        return p.stdout

    serial = selected_device(run('devices').decode('ascii'))
    if (run('-s', serial, 'shell', 'getprop', 'ro.board.platform').strip() != b'mt6897'
            or b'edge 60 pro' not in run('-s', serial, 'shell', 'getprop', 'ro.product.model').lower()):
        ap.error('Device does not match Cybert')
    blob = run('-s', serial, 'exec-out', 'su -c "cat /sys/firmware/fdt"')
    print(json.dumps(audit(blob), indent=2))


if __name__ == '__main__':
    main()
