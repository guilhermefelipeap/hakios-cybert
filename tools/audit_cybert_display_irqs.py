"""Compare declared display INTIDs with Android IRQ counters, read-only."""
import argparse
import json
import re
import subprocess
import time

from audit_cybert_android_readiness import selected_device

EXPECTED = {386: '14001000.disp-mutex0', 400: '1400d000.dsi',
            444: '1420d000.dsi', 474: '1e802000.iommu',
            479: '1e810000.iommu', **dict.fromkeys(range(616, 621), '13000000.mali')}
for group, base, first in ((0, 0x14402000, 419), (1, 0x14602000, 463)):
    for i in range(4):
        EXPECTED[first + i] = f'{base + i * 0x1000:x}.disp{"1" if group else ""}-ovl{i}'


def parse_snapshot(raw):
    lines = raw.splitlines()
    if not lines or not re.fullmatch(r'\s*CPU\d+(?:\s+CPU\d+)*\s*', lines[0]):
        raise ValueError('Missing CPU counter header')
    cpus = tuple(lines[0].split())
    pattern = re.compile(r'^\s*(\d+):\s+((?:\d+\s+){' + str(len(cpus)) + r'})GICv3\s+(\d+)\s+\S+\s+(.+)$')
    records = {}
    for line in lines[1:]:
        match = pattern.fullmatch(line)
        if not match:
            continue
        irq, counts, hwirq, label = match.groups()
        hwirq = int(hwirq)
        if hwirq not in EXPECTED:
            continue
        if hwirq in records:
            raise ValueError('Duplicate GIC INTID')
        names = [n.strip() for n in label.split(',')]
        records[hwirq] = (int(irq), tuple(map(int, counts.split())), EXPECTED[hwirq] in names)
    if not records:
        raise ValueError('No expected GIC records found')
    return cpus, records


def compare(before, after):
    cpus, a = parse_snapshot(before)
    cpus_after, b = parse_snapshot(after)
    results = []
    for intid, name in sorted(EXPECTED.items()):
        old, new = a.get(intid), b.get(intid)
        delta = None
        registered_match = bool(new and new[2])
        if (old and new and old[0] == new[0] and old[2] and new[2]
                and cpus == cpus_after and all(y >= x for x, y in zip(old[1], new[1]))):
            delta = sum(new[1]) - sum(old[1])
        results.append({'intid': intid, 'expected_handler': name,
                        'linux_irq': new[0] if new else None,
                        'handler_matches': registered_match,
                        'counter_total': sum(new[1]) if registered_match else None,
                        'counter_delta': delta})
    return {'interrupts': results, 'cpu_header_stable': cpus == cpus_after,
            'actual_scanout_verified': False, 'dma_mapping_verified': False,
            'scope': 'Android IRQ registration/counters only; no MMIO, GPU or scanout validation'}


def drm_snapshot(read):
    """Fixed sysfs paths only; unavailable values stay unknown."""
    connector = '/sys/class/drm/card0-DSI-1/'
    state = {}
    for prop, allowed in (('status', ('connected', 'disconnected', 'unknown')),
                          ('enabled', ('enabled', 'disabled')),
                          ('dpms', ('On', 'Off', 'Standby', 'Suspend'))):
        value = read('cat', connector + prop)
        state[prop] = value if value in allowed else None
    modes = read('cat', connector + 'modes')
    state['listed_modes'] = (sorted(set(modes.splitlines())) if modes and
                             all(re.fullmatch(r'[1-9][0-9]{0,4}x[1-9][0-9]{0,4}', x)
                                 for x in modes.splitlines()) else None)
    bases = {'drm_master': '/sys/class/drm/card0/device'}
    bases.update({EXPECTED[i]: '/sys/bus/platform/devices/' + EXPECTED[i]
                  for i in (419, 420, 421, 422, 463, 464, 465, 466)})
    binding = {}
    for name, path in bases.items():
        link = read('readlink', path + '/iommu')
        binding[name] = (None if link is None else bool(re.fullmatch(
            r'(?:\.\./)+1e802000\.iommu/iommu/mtk-iommu\.0x0*1e802000', link)))
    state['display_iommu_binding_matches'] = binding
    state['all_display_bindings_observed'] = all(x is True for x in binding.values())
    state['scope'] = 'Android sysfs device associations only; no IOVA translation or scanout confirmation'
    return state


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--adb', default='adb')
    parser.add_argument('--seconds', type=int, choices=range(1, 31), default=5, metavar='1..30')
    parser.add_argument('--drm', action='store_true', help='Also read fixed DRM connector and IOMMU sysfs attributes')
    args = parser.parse_args()

    def run(*cmd):
        p = subprocess.run([args.adb, *cmd], capture_output=True, timeout=30)
        if p.returncode:
            raise RuntimeError('ADB read failed; raw output withheld')
        return p.stdout.decode('ascii', errors='replace')

    serial = selected_device(run('devices'))
    if (run('-s', serial, 'shell', 'getprop', 'ro.board.platform').strip() != 'mt6897'
            or 'edge 60 pro' not in run('-s', serial, 'shell', 'getprop', 'ro.product.model').lower()):
        parser.error('Device does not match Cybert')
    def read_optional(*cmd):
        try:
            return run('-s', serial, 'shell', *cmd).strip()
        except (RuntimeError, subprocess.TimeoutExpired):
            return None

    before_drm = drm_snapshot(read_optional) if args.drm else None
    before = run('-s', serial, 'shell', 'cat', '/proc/interrupts')
    time.sleep(args.seconds)
    after = run('-s', serial, 'shell', 'cat', '/proc/interrupts')
    result = compare(before, after)
    if args.drm:
        result['drm_before'] = before_drm
        result['drm_after'] = drm_snapshot(read_optional)
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
