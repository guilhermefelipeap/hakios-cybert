"""Read-only Android display topology (not a physical scanout or DMA test)."""
import argparse
import json
import re
import struct
import subprocess

from audit_cybert_android_readiness import selected_device


KEEP = {'compatible', 'status', 'reg', 'ranges', '#address-cells', '#size-cells',
        'phandle', 'linux,phandle', 'interrupt-parent', 'interrupts',
        'interrupts-extended', 'interrupt-names', '#interrupt-cells',
        'iommus', '#iommu-cells', 'mediatek,larb'}
DISPLAY = re.compile(r'(^|[-_,])(ovl\d*|dsi\d*|disp\d*|display\d*|mmsys\d*|mdpsys\d*|iommu\d*|larb\d*|mali|gpu)([-_,@]|$)', re.I)


def nodes(blob):
    if len(blob) < 40:
        raise ValueError('Truncated FDT')
    magic, total, so, st, ro, version, compat, _, sl, sz = struct.unpack_from('>10I', blob)
    if (magic != 0xd00dfeed or total != len(blob) or version != 17 or compat > 17
            or not 40 <= ro < so <= st or ro % 8 or so % 4 or so + sz > st or st + sl > total):
        raise ValueError('Invalid FDT layout')
    data, strings = blob[so:so+sz], blob[st:st+sl]
    result, stack, pos = {}, [], 0

    def string(buf, offset):
        end = buf.find(b'\0', offset)
        if end < 0:
            raise ValueError('Unterminated FDT string')
        return buf[offset:end].decode('ascii'), end + 1

    while pos + 4 <= len(data):
        token, = struct.unpack_from('>I', data, pos)
        pos += 4
        if token == 1:
            name, pos = string(data, pos)
            pos = (pos + 3) & ~3
            if (not stack and (name or result)) or (stack and (not name or '/' in name)):
                raise ValueError('Invalid FDT node')
            stack.append(name)
            path = '/'.join(stack) or '/'
            if path in result:
                raise ValueError('Duplicate node')
            result[path] = {}
        elif token == 2:
            if not stack:
                raise ValueError('Unbalanced FDT')
            stack.pop()
        elif token == 3:
            if not stack or pos + 8 > len(data):
                raise ValueError('Invalid property')
            n, off = struct.unpack_from('>II', data, pos)
            pos += 8
            if pos + n > len(data):
                raise ValueError('Truncated property')
            name, _ = string(strings, off)
            if name in KEEP:
                props = result['/'.join(stack) or '/']
                if name in props:
                    raise ValueError('Duplicate property')
                props[name] = data[pos:pos+n]
            pos = (pos+n+3) & ~3
        elif token == 4:
            continue
        elif token == 9 and not stack and '/' in result:
            return result
        else:
            raise ValueError('Invalid FDT token')
    raise ValueError('Missing FDT end')


def cells(raw):
    if len(raw) % 4:
        raise ValueError('Invalid cell array')
    return list(struct.unpack('>' + 'I' * (len(raw)//4), raw))


def strings(raw):
    if raw and raw[-1] != 0:
        raise ValueError('Invalid string list')
    return [s.decode('ascii') for s in raw.split(b'\0') if s]


def gic_spis(irq, compatible, widths):
    """GICv3 binding permits four cells; the SPI affinity cell must be zero."""
    v3 = 'arm,gic-v3' in compatible
    if not v3 and not any(c in ('arm,gic-400', 'arm,cortex-a15-gic') for c in compatible):
        return []
    if widths not in ([3], [4]) or (widths == [4] and not v3):
        return []
    width = widths[0]
    if len(irq) % width:
        return []
    return [irq[i+1] for i in range(0, len(irq), width)
            if irq[i] == 0 and irq[i+1] <= 987 and irq[i+2] in (1, 4)
            and (width == 3 or irq[i+3] == 0)]


def focus_record(record):
    name = record['node'].rsplit('/', 1)[-1]
    return bool(re.fullmatch(r'(?:disp1?-ovl\d+|dsi\d*|disp-mutex0|mali)@.+|dsi-te|smi-larb(?:0|1|20|21)@.+', name)
                or 'mediatek,mt6897-disp-iommu' in record['compatible']
                or 'mediatek,mt6897-mdp-iommu' in record['compatible'])


def audit(blob, focus=False):
    tree = nodes(blob)
    handles = {}
    for path, p in tree.items():
        for key in ('phandle', 'linux,phandle'):
            if key in p:
                value = cells(p[key])
                if len(value) != 1 or (value[0] in handles and handles[value[0]] != path):
                    raise ValueError('Invalid phandle')
                handles[value[0]] = path

    def parent(path):
        return path.rsplit('/', 1)[0] or '/'

    def iommu_refs(raw):
        vals = cells(raw)
        refs, pos = [], 0
        while pos < len(vals):
            path = handles.get(vals[pos])
            spec = tree.get(path, {})
            widths = cells(spec.get('#iommu-cells', b''))
            if not path or len(widths) != 1 or widths[0] > len(vals) - pos - 1:
                return None
            end = pos + 1 + widths[0]
            refs.append({'provider': path, 'compatible': strings(spec.get('compatible', b'')),
                         'args': vals[pos+1:end]})
            pos = end
        return refs

    records = []
    for path, p in tree.items():
        compatible = strings(p.get('compatible', b''))
        if not DISPLAY.search(path.rsplit('/', 1)[-1]) and not any(DISPLAY.search(c) for c in compatible):
            continue
        bus = tree[parent(path)]
        irq_path = None
        current = path
        enabled = True
        while True:
            here = tree[current]
            status = strings(here.get('status', b''))
            enabled &= not status or status == ['okay'] or status == ['ok']
            if irq_path is None and 'interrupt-parent' in here:
                vals = cells(here['interrupt-parent'])
                irq_path = handles.get(vals[0], '') if len(vals) == 1 else ''
            if current == '/':
                break
            current = parent(current)
        irq = cells(p.get('interrupts', b''))
        provider = tree.get(irq_path, {})
        irq_compat = strings(provider.get('compatible', b''))
        irq_width = cells(provider.get('#interrupt-cells', b''))
        gic_spi = gic_spis(irq, irq_compat, irq_width)
        records.append({'node': path, 'compatible': compatible, 'dt_enabled': bool(enabled),
                        'reg_cells': [hex(v) for v in cells(p.get('reg', b''))],
                        'parent_address_cells': cells(bus.get('#address-cells', b'')),
                        'parent_size_cells': cells(bus.get('#size-cells', b'')),
                        'parent_ranges': 'absent' if 'ranges' not in bus else 'nonempty' if bus['ranges'] else 'identity',
                        'interrupt_cells': irq, 'interrupt_names': strings(p.get('interrupt-names', b'')),
                        'interrupt_parent_compatible': irq_compat,
                        'interrupt_parent_cells': irq_width, 'gic_spi_numbers': gic_spi,
                        'interrupts_extended_cells': cells(p.get('interrupts-extended', b'')),
                        'iommu_cells': cells(p.get('iommus', b'')),
                        'iommu_refs': iommu_refs(p.get('iommus', b'')),
                        'larb_cells': cells(p.get('mediatek,larb', b''))})
    return {'matching_nodes': len(records), 'nodes': [r for r in records if focus_record(r)] if focus else records,
            'actual_scanout_verified': False, 'dma_mapping_verified': False,
            'scope': 'Android FDT declarations only, not live register state, LK handoff or permission to program hardware'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--adb', default='adb')
    parser.add_argument('--authorized-root-read', action='store_true', required=True)
    parser.add_argument('--focus', action='store_true', help='Limit output to display controllers, GPU and relevant IOMMUs/larbs')
    args = parser.parse_args()

    def run(*cmd):
        p = subprocess.run([args.adb, *cmd], capture_output=True, timeout=30)
        if p.returncode:
            raise RuntimeError('ADB read failed; raw output withheld')
        return p.stdout

    serial = selected_device(run('devices').decode('ascii'))
    if (run('-s', serial, 'shell', 'getprop', 'ro.board.platform').strip() != b'mt6897' or
            b'edge 60 pro' not in run('-s', serial, 'shell', 'getprop', 'ro.product.model').lower()):
        parser.error('Device does not match Cybert')
    print(json.dumps(audit(run('-s', serial, 'exec-out', 'su -c "cat /sys/firmware/fdt"'), focus=args.focus),
                     separators=(',', ':') if args.focus else None, indent=None if args.focus else 2))


if __name__ == '__main__':
    main()
