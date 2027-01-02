"""Read-only Android CPU and RAM capability inventory for the Cybert port.

No root, reboot, push, partition access, or settings changes. Linux-reported
features are not a bare-metal PAC/VA test. Device identifiers are not printed.
"""
import argparse
import json
import re
import subprocess
from pathlib import Path


def cpu_inventory(text):
    online = set()
    feature_sets = []
    for line in text.splitlines():
        key, sep, value = line.partition(':')
        if not sep:
            continue
        key, value = key.strip().lower(), value.strip()
        if key == 'processor' and value.isdigit():
            online.add(int(value))
        elif key == 'features':
            feature_sets.append(set(value.lower().split()))
    common = set.intersection(*feature_sets) if feature_sets else set()
    return {'cpu_records': len(online), 'feature_records': len(feature_sets),
            'features_common_to_reported_records': sorted(common),
            'address_pac_reported': 'paca' in common if feature_sets else None,
            'generic_pac_reported': 'pacg' in common if feature_sets else None,
            'runtime_va43_verified': False, 'runtime_pac_verified': False}


def memory_inventory(text):
    match = re.search(r'^MemTotal:\s+(\d+)\s+kB\s*$', text, re.M)
    return {'android_memtotal_kib': int(match.group(1)) if match else None,
            'contiguous_ram_window_measured': False}


def selected_device(text):
    rows = []
    for line in text.splitlines():
        fields = line.split()
        if len(fields) >= 2 and fields[1] in ('device', 'unauthorized', 'offline', 'recovery', 'sideload', 'bootloader'):
            rows.append((fields[0], fields[1]))
    if len(rows) != 1 or rows[0][1] != 'device':
        raise ValueError('Connect exactly one authorized Android device in normal Android mode')
    return rows[0][0]


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--adb', default='adb', help='Path to trusted platform-tools adb')
    args = ap.parse_args()

    def run(*argv):
        result = subprocess.run([args.adb, *argv], capture_output=True, text=True, timeout=20)
        if result.returncode:
            raise RuntimeError(f'ADB command failed ({result.returncode})')
        return result.stdout.strip()

    try:
        serial = selected_device(run('devices'))
        def shell(*argv):
            return run('-s', serial, 'shell', *argv)
        model = shell('getprop', 'ro.product.model')
        platform = shell('getprop', 'ro.board.platform')
        if platform.lower() != 'mt6897' or 'edge 60 pro' not in model.lower():
            raise ValueError('Connected Android device is not the Motorola Edge 60 Pro / MT6897 target')
        result = {'model': model, 'platform': platform,
                  'android_build': shell('getprop', 'ro.build.display.id'),
                  'slot_property': shell('getprop', 'ro.boot.slot_suffix'),
                  'verified_boot_property': shell('getprop', 'ro.boot.verifiedbootstate'),
                  'cpu': cpu_inventory(shell('cat', '/proc/cpuinfo')),
                  'memory': memory_inventory(shell('cat', '/proc/meminfo')),
                  'device_installation_ready': False,
                  'scope': 'Normal Android read-only observations, not independent bootloader, RAM window, or iOS validation'}
        print(json.dumps(result, indent=2))
    except (ValueError, RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        ap.exit(2, f'Inventory stopped: {exc}\n')


if __name__ == '__main__':
    main()
