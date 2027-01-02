"""Review saved Fastboot/Android observations. Never communicates with a device."""
import argparse
import json
from pathlib import Path
import re


def review(fastboot, android_slot, build):
    issues = []
    def variable(name):
        values = re.findall(r'^[ \t]*(?:\(bootloader\)[ \t]*)?' + re.escape(name)
                            + r':[ \t]*([^\r\n]+)', fastboot, re.M)
        unique = {v.strip() for v in values}
        return unique.pop() if len(unique) == 1 else None

    product = variable('product')
    slot = variable('current-slot')
    secure = variable('securestate')
    userspace = variable('is-userspace')
    android_slot = android_slot.strip()
    build = build.strip()
    if product != 'cybert':
        issues.append('Produto ausente, divergente ou ambíguo')
    if slot not in ('a', 'b'):
        issues.append('Slot Fastboot desconhecido')
    if android_slot not in ('_a', '_b') or android_slot != '_' + (slot or ''):
        issues.append('Slot Android ausente ou divergente do Fastboot')
    if secure != 'flashing_unlocked':
        issues.append('Estado de desbloqueio não confirmado')
    if userspace != 'no':
        issues.append('Modo LK não confirmado')
    if build != 'A171VVH.36-27':
        issues.append('Build diferente da referência local A171VVH.36-27')
    return {
        'observed': {'product': product, 'fastboot_slot': slot, 'android_slot': android_slot,
                     'securestate': secure, 'is_userspace': userspace, 'build': build},
        'issues': issues,
        'installed_partition_hashes_verified': False,
        'write_authorized': False,
        'note': 'Observações podem estar desatualizadas. Nenhuma partição foi lida.',
    }


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--fastboot-log', required=True, type=Path)
    p.add_argument('--android-slot', required=True)
    p.add_argument('--build', required=True)
    a = p.parse_args()
    try:
        result = review(a.fastboot_log.read_text(encoding='utf8-sig'), a.android_slot, a.build)
    except OSError as exc:
        p.error(str(exc))
    print(json.dumps(result, indent=2, ensure_ascii=False))
    return int(bool(result['issues']))


if __name__ == '__main__':
    raise SystemExit(main())
