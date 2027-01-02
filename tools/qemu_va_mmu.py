"""Run a disposable, offline ARM64 mixed-width page-table and PAC test."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

from qemu_cpu_id import build_guest


FRAME = ['CYBERT VA MMU BEGIN', 'CYBERT VA MMU ALIASES OK',
         'CYBERT VA MMU PAC BOTH OK; VA43 NO-OVERLAP', 'CYBERT VA MMU END']


def assess(serial, status):
    rows = serial.splitlines()
    marker_rows = [row for row in rows if row.startswith('CYBERT VA MMU ')]
    complete = marker_rows == FRAME and status == 0
    return {'qemu_exit_status': status, 'mixed_width_mmu_verified': complete,
            'synthetic_pac_both_aliases_verified': complete,
            'va43_no_overlap_observed': complete,
            'scope': 'Standalone real page tables at EL1; no XNU, userland, or phone boot'}


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--cpu', choices=('neoverse-n2', 'cortex-a710'), default='neoverse-n2')
    args = p.parse_args()
    qemu = shutil.which('qemu-system-aarch64')
    if not qemu:
        p.error('qemu-system-aarch64 is not installed')
    with tempfile.TemporaryDirectory(prefix='cybert-va-mmu-') as directory:
        image = build_guest(Path(directory), standalone_pac=True, source=Path(__file__).with_suffix('.S'))
        cmd = [qemu, '-M', 'virt,gic-version=3', '-cpu', args.cpu, '-smp', '1', '-m', '128M',
               '-display', 'none', '-serial', 'stdio', '-monitor', 'none', '-no-reboot',
               '-nic', 'none', '-kernel', str(image)]
        try:
            proc = subprocess.run(cmd, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                  stderr=subprocess.STDOUT, timeout=10, check=False)
            serial, status = proc.stdout.decode(errors='replace'), proc.returncode
        except subprocess.TimeoutExpired as exc:
            serial, status = (exc.stdout or b'').decode(errors='replace'), 'timeout'
    result = {'cpu': args.cpu, 'serial': serial, **assess(serial, status)}
    print(json.dumps(result, indent=2))
    if not result['mixed_width_mmu_verified']:
        raise SystemExit('Standalone MMU/PAC experiment did not pass')


if __name__ == '__main__':
    main()
