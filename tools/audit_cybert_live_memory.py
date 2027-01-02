"""Read live Android DT memory properties only; never allocate physical RAM.

The Android DT is not necessarily the LK handoff and cannot authorize boot.
No root, device files, partition operations, or serial disclosure.
"""
import argparse
import json
import re
import struct
import subprocess

from audit_cybert_android_readiness import selected_device

WINDOWS = {'efi_pe': (0x50000000, 0x52000000),
           'phone_efi_pool': (0x52000000, 0x90000000),
           'xnup_staging': (0xf0000000, 0xf4000000)}
SCRIPT = r'''
dt=/proc/device-tree
emit() {
  if [ -r "$2" ]; then
    printf '%s|' "$1"
    od -An -v -tx1 "$2" | tr -d ' \n'
    printf '\n'
  fi
}
emit root_addr "$dt/#address-cells"
emit root_size "$dt/#size-cells"
emit reserved_addr "$dt/reserved-memory/#address-cells"
emit reserved_size "$dt/reserved-memory/#size-cells"
emit reserved_ranges "$dt/reserved-memory/ranges"
for n in "$dt"/memory "$dt"/memory@*; do
  [ -d "$n" ] || continue
  emit "memory/${n##*/}" "$n/reg"
done
for n in "$dt"/reserved-memory/*; do
  [ -d "$n" ] || continue
  printf 'node/%s|\n' "${n##*/}"
  emit "reg/${n##*/}" "$n/reg"
  emit "size/${n##*/}" "$n/size"
  if [ ! -e "$n/reg" ] && [ -e "$n/size" ]; then
    emit "alignment/${n##*/}" "$n/alignment"
    emit "alloc-ranges/${n##*/}" "$n/alloc-ranges"
    emit "no-map/${n##*/}" "$n/no-map"
    emit "reusable/${n##*/}" "$n/reusable"
  fi
done
'''


def parse_report(text):
    props = {}
    for line in text.splitlines():
        key, sep, val = line.partition('|')
        if not sep or key in props or not re.fullmatch(r'[a-zA-Z0-9_@,.+/#-]+', key):
            raise ValueError('Invalid or duplicate DT property record')
        props[key] = bytes.fromhex(val)
    def cells(key):
        raw = props.get(key, b'')
        if len(raw) != 4:
            raise ValueError(f'Missing or invalid {key}')
        value = struct.unpack('>I', raw)[0]
        if value not in (1, 2):
            raise ValueError(f'Unsupported cell width for {key}')
        return value
    ac, sc = cells('root_addr'), cells('root_size')
    rac, rsc = cells('reserved_addr'), cells('reserved_size')
    if 'reserved_ranges' not in props or props['reserved_ranges']:
        raise ValueError('Reserved-memory address translation unknown')
    def pairs(raw, a, s):
        stride = 4*(a+s)
        if not raw or len(raw) % stride:
            raise ValueError('Invalid reg tuple')
        for i in range(0, len(raw), stride):
            start = int.from_bytes(raw[i:i+4*a], 'big')
            size = int.from_bytes(raw[i+4*a:i+stride], 'big')
            if not size or start+size > 2**64-1:
                raise ValueError('Invalid memory interval')
            yield start, start+size
    banks = [r for k,v in props.items() if k.startswith('memory/') for r in pairs(v,ac,sc)]
    if not banks:
        raise ValueError('No memory banks observed')
    fixed, dynamic, unknown, requests = [], [], [], []
    for key in props:
        if not key.startswith('node/'):
            continue
        name = key[5:]
        if 'reg/'+name in props:
            fixed.extend((name, a, b) for a,b in pairs(props['reg/'+name],rac,rsc))
        elif 'size/'+name in props:
            dynamic.append(name)
            def scalar(prop):
                raw = props.get(prop+'/'+name)
                if raw is None:
                    return None
                if len(raw) != rsc*4 or not int.from_bytes(raw, 'big'):
                    raise ValueError('Invalid dynamic reservation '+prop)
                return int.from_bytes(raw, 'big')
            allowed = props.get('alloc-ranges/'+name)
            ranges = None if allowed is None else [
                {'base': hex(a), 'size_bytes': b-a} for a,b in pairs(allowed,rac,rsc)]
            requests.append({'node': name, 'requested_bytes': scalar('size'),
                             'alignment_bytes': scalar('alignment'),
                             'allocation_constraints': ranges,
                             'no_map': 'no-map/'+name in props,
                             'reusable': 'reusable/'+name in props,
                             'resolved_physical_address': False})
        else:
            unknown.append(name)
    # Conservative page rounding matches the loader exclusions.
    rounded = [(n,a & ~4095,(b+4095)&~4095) for n,a,b in fixed]
    windows = {}
    for name,(a,b) in WINDOWS.items():
        overlaps = sorted({n for n,x,y in rounded if a < y and x < b})
        windows[name] = {'inside_one_reported_bank': any(x<=a and b<=y for x,y in banks),
                         'fixed_reservation_overlap_count': len(overlaps),
                         'overlapping_nodes': overlaps}
    return {'banks': [{'base': hex(a),'size_bytes': b-a} for a,b in banks],
            'fixed_reservation_count': len(fixed), 'dynamic_reservation_nodes': sorted(dynamic),
            'dynamic_reservation_requests': sorted(requests, key=lambda r:r['node']),
            'dynamic_requested_bytes_total': sum(r['requested_bytes'] for r in requests),
            'unknown_reservation_nodes': sorted(unknown), 'loader_window_comparison': windows,
            'fdt_memreserve_header_inspected': False,
            'physical_ram_window_verified': False, 'device_installation_ready': False,
            'scope': 'Live Android DT property inventory only; not raw LK FDT, physical availability or allocation approval'}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--adb', default='adb')
    args = ap.parse_args()
    def run(*cmd):
        return subprocess.run([args.adb,*cmd],check=True,capture_output=True,text=True,timeout=30).stdout
    serial = selected_device(run('devices'))
    if run('-s',serial,'shell','getprop','ro.board.platform').strip() != 'mt6897' or 'edge 60 pro' not in run('-s',serial,'shell','getprop','ro.product.model').lower():
        ap.error('Device does not match Cybert')
    print(json.dumps(parse_report(run('-s',serial,'shell',SCRIPT)),indent=2))


if __name__ == '__main__':
    main()
