"""Host-side QEMU smoke test for the Cybert diagnostic root."""
from pathlib import Path
import argparse
import os
import subprocess
import tempfile
import sys
import re

base = Path(__file__).resolve().parents[2]
images = Path('hakios-cybert/loader/mt6897/build/ios27-offline')
runner = Path('upstream/hakios-xnu-kernel/tools/qemu-kernel.sh')
marker = 'a shell on the console'


def memory_metrics(serial):
    def single(pattern, radix=10):
        matches = re.findall(pattern, serial, re.M)
        return int(matches[0], radix) if len(matches) == 1 else None

    # Darwin rounds large spans to whole GiB in the parenthesized label.
    spans = re.findall(r'^compressor +: 0x([\da-f]+) - 0x([\da-f]+) \(\d+[MG]\)$', serial, re.M)
    compressor = None
    if len(spans) == 1:
        start, end = (int(x, 16) for x in spans[0])
        if end > start:
            compressor = (end - start) // 2**20
    return {
        'window_MiB': (single(r'^phys window [\da-f]+ size ([\da-f]+), claim status 0$', 16) or 0) // 2**20,
        'hw.memsize': single(r'^hw\.memsize: +(\d+)$'),
        'launchd_MiB': single(r'^[ \t]*memory +(\d+) MB$'),
        'compressor_MiB': compressor,
        'hw.activecpu': single(r'^hw\.activecpu: +(\d+)$'),
    }


def assess(serial, cpus, compressed, interactive, userspace=False):
    checks = {
        'Darwin': 'Darwin Kernel Version 12377.121.6:' in serial,
        'APFS': 'BSD root: md0' in serial and 'apfs: volume 0 "Root"' in serial,
        'PID 1': '/sbin/launchd, pid 1' in serial,
        'shell': marker in serial,
        'CPU': re.search(rf'(?m)^[ \t]*processors[ \t]+{cpus}[ \t]*$', serial),
        'panic detectado': 'panic(' not in serial,
    }
    if compressed:
        checks['compressao'] = ('vm_compression_limit=131072' in serial and
                                re.search(r'(?m)^compressor\s*:[^\n]*\(2048M\)', serial))
    if interactive:
        shell = serial.partition(marker)[2]
        metrics = memory_metrics(serial)
        size = metrics['hw.memsize'] or 0
        checks['memoria'] = (0 < size <= metrics['window_MiB'] * 2**20 and
                             size // 2**20 == metrics['launchd_MiB'])
        checks['compressor'] = metrics['compressor_MiB']
        # The console can echo several commands before their output arrives.
        processes = list(re.finditer(
            r'(?m)^(?:# )?[ \t]*PID +PPID +UID +NAME[ \t]*\n+'
            r'[ \t]*1 +0 +0 +launchd[ \t]*$', shell))
        checks['ps launchd'] = bool(processes)
        checks['hw.ncpu'] = re.search(rf'(?m)^hw\.ncpu: +{cpus}[ \t]*$', shell)
        checks['hw.activecpu'] = re.search(rf'(?m)^hw\.activecpu: +{cpus}[ \t]*$', shell)
    if userspace and interactive:
        output = serial.partition(marker)[2]
        checks.update({
            'pagesize': 'hw.pagesize: 16384' in output,
            'release': 'kern.osrelease: 12377.121.6' in output,
            'mmap': re.search(r'mmap: /sbin/launchd, [1-9]\d* bytes: its pages and its reads agree', output),
            'fork': re.search(r'fork: child \d+ saw 2 in its copy, the parent still 1', output),
            'shm': '16 KB shared with a child, its writes seen at both ends' in output,
            'ps final': (len(processes) == 2 and
                         processes[0].end() < output.find('mmap: /sbin/launchd') <
                         output.find('16 KB shared with a child') < processes[1].start()),
        })
    return [key for key, ok in checks.items() if not ok]


def test_boot(smp=False, memory=False, userspace=False):
    interactive = smp or memory or userspace
    logs = base / 'hakios-cybert/logs'
    logs.mkdir(exist_ok=True)
    folder = Path(tempfile.mkdtemp(prefix='qemu-', dir=logs))
    print('Registros:', folder, flush=True)
    cases = [(f'smp-{n}', n, True) for n in (2, 4, 8)] if smp else [
        ('base', 1, False), ('compressao', 1, True)]
    if memory:
        cases = [(f'{ram}G-{mode}', 1, mode == 'limit')
                 for ram in (6, 8, 5) for mode in ('base', 'limit')]
    if userspace:
        cases = [('userspace', 1, True)]
    failed = False
    for name, cpus, compressed in cases:
        extra = ' vm_compression_limit=131072' if compressed else ''
        log = folder / (name + '.log')
        print('Teste', name, '- aguarde ate 3 minutos.', flush=True)
        prefix = ['wsl.exe', '-d', 'Ubuntu-24.04', '--exec'] if sys.platform == 'win32' else []
        command = prefix + ['/bin/bash',
                   runner.as_posix(), '--seconds', '180', '--cpus', str(cpus),
                   '--log', log.relative_to(base).as_posix(),
                   '--until', marker + r'|panic\(',
                   '--ramdisk', (images/'root.apfs').as_posix(),
                   '--boot-args', 'rd=md0' + extra, (images/'kernel.bin').as_posix()]
        if interactive:
            commands = 'sysctl hw.ncpu hw.activecpu hw.memsize'
            if userspace:
                commands += r' hw.pagesize kern.osrelease\nps\nmmap /sbin/launchd\nfork\nshm'
            command[-1:-1] = ['--type', commands + r'\nps\n', '--after', '2']
        env = os.environ.copy()
        if memory:
            env['QEMU_MEMORY'] = name.split('-')[0]
            env['WSLENV'] = 'QEMU_MEMORY:' + env.get('WSLENV', '')
        if sys.platform.startswith('linux'):
            env.setdefault('QEMU_SERIAL_FIFO', '1')
        result = subprocess.run(command, env=env, cwd=base, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        output = result.stdout.decode('utf-16-le' if b'\0' in result.stdout else 'utf8', 'replace')
        (folder / (name + '-console.txt')).write_text(output, encoding='utf8')
        serial = log.read_text(encoding='utf8', errors='replace') if log.exists() else ''
        errors = assess(serial, cpus, compressed, interactive, userspace) if serial else ['sem log serial']
        if 'Wsl/E_ACCESSDENIED' in output:
            errors = ['acesso ao WSL negado antes do boot']
        elif result.returncode:
            errors.append('execucao QEMU')
        summary = name + ': ' + ('inconclusivo/falha: ' + ', '.join(errors) if errors else 'OK')
        if interactive:
            summary += ' ' + str(memory_metrics(serial))
        print(summary, flush=True)
        with (folder / 'resumo.txt').open('a', encoding='utf8') as report:
            print(summary, file=report)
        if errors:
            failed = True
            print((output + '\n' + serial[-900:])[-1800:].encode('ascii','replace').decode())
            if not serial:
                break
    return int(failed)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    group = parser.add_mutually_exclusive_group()
    group.add_argument('--smp', action='store_true')
    group.add_argument('--memory', action='store_true')
    group.add_argument('--userspace', action='store_true')
    args = parser.parse_args()
    sys.exit(test_boot(args.smp, args.memory, args.userspace))
