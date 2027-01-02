"""Probe real virtual ARM CPU ID registers before loading the iOS test image.

No IPSW, APFS, Android device or physical disk access. The guest only reads
architectural feature registers. Capability advertisement is not runtime PAC.
"""
import argparse
import json
import re
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path
from qemu_resident_probe import CPU_MODELS, PAC_CPU_MODELS, select_cpu

REGISTERS = ('CurrentEL', 'MIDR_EL1', 'ID_AA64MMFR0_EL1',
             'ID_AA64MMFR2_EL1', 'ID_AA64ISAR1_EL1', 'ID_AA64ISAR2_EL1')
BEGIN = 'CYBERT CPU ID BEGIN'
END = 'CYBERT CPU ID END'
PAC_BEGIN = 'CYBERT PAC BEGIN'
PAC_END = 'CYBERT PAC END'
LAYOUT_BEGIN = 'CYBERT VA LAYOUT BEGIN'
LAYOUT_END = 'CYBERT VA LAYOUT END'


def parse_va_layout(serial):
    lines = serial.splitlines()
    if lines.count(LAYOUT_BEGIN) != 1 or lines.count(LAYOUT_END) != 1:
        raise ValueError('Missing or repeated VA layout frame')
    start, end = lines.index(LAYOUT_BEGIN), lines.index(LAYOUT_END)
    if end != start+3 or lines.count(PAC_END) != 1 or lines.index(PAC_END) >= start:
        raise ValueError('Malformed or failed VA layout frame')
    result = {}
    for width, line in zip((38, 43), lines[start+1:end]):
        match = re.fullmatch(rf'CYBERT VA{width} (OVERLAP|NO-OVERLAP)', line)
        if not match:
            raise ValueError('Unexpected VA layout record')
        result[f'va{width}_overlap_observed'] = match[1] == 'OVERLAP'
    return result


def parse_pac_roundtrip(serial):
    lines = serial.splitlines()
    if lines.count(PAC_BEGIN) != 1 or lines.count(PAC_END) != 1:
        raise ValueError('Missing or repeated standalone PAC frame')
    begin, end = lines.index(PAC_BEGIN), lines.index(PAC_END)
    if end != begin+2 or lines.count(END) != 1 or lines.index(END) >= begin:
        raise ValueError('Malformed standalone PAC frame')
    statuses = {'CYBERT PAC ROUNDTRIP OK': 'passed',
                'CYBERT PAC ROUNDTRIP FAILED': 'failed',
                'CYBERT PAC UNSUPPORTED CONTEXT': 'unsupported'}
    if lines[begin+1] not in statuses:
        raise ValueError('Unexpected standalone PAC result')
    return statuses[lines[begin+1]]


def parse_registers(serial):
    lines = serial.splitlines()
    if lines.count(BEGIN) != 1 or lines.count(END) != 1:
        raise ValueError('Incomplete or repeated CPU identification frame')
    start, end = lines.index(BEGIN), lines.index(END)
    if start >= end:
        raise ValueError('CPU identification frame is out of order')
    values = {}
    for line in lines[start+1:end]:
        match = re.fullmatch(r'([A-Za-z0-9_]+)=([0-9a-fA-F]{16})', line)
        if not match or match[1] not in REGISTERS or match[1] in values:
            raise ValueError(f'Unexpected register record: {line}')
        values[match[1]] = int(match[2], 16)
    if set(values) != set(REGISTERS) or values['CurrentEL'] not in (4, 8, 12):
        raise ValueError('Missing register or unexpected exception level')
    return values


def describe(values):
    # ARM architecture ID registers: VARange [19:16], APA [7:4],
    # API [11:8], APA3 [15:12] in ISAR2. Nonzero supported encodings
    # are a capability advertisement, not proof of use by guest XNU.
    varange = (values['ID_AA64MMFR2_EL1'] >> 16) & 15
    apa = (values['ID_AA64ISAR1_EL1'] >> 4) & 15
    api = (values['ID_AA64ISAR1_EL1'] >> 8) & 15
    apa3 = (values['ID_AA64ISAR2_EL1'] >> 12) & 15
    # 1..5 cover the address-authentication encodings through FPACCOMBINE
    # relevant to our candidate cores. Treat other values conservatively.
    advertised = any(1 <= v <= 5 for v in (apa, api, apa3))
    return dict(exception_level=values['CurrentEL'] >> 2,
                varange=varange, apa=apa, api=api, apa3=apa3,
                varange_matches_xnu_assertion=varange == 0,
                address_pac_advertised=advertised,
                cpu_candidate=(varange == 0 and advertised),
                runtime_pac_verified=False,
                registers={k: f'0x{v:016x}' for k, v in values.items()})


def build_guest(directory, standalone_pac=False, va_layout=False, source=None):
    clang = shutil.which('clang') or shutil.which('clang-20')
    linker = shutil.which('ld.lld') or shutil.which('ld.lld-20')
    if not clang or not linker:
        raise RuntimeError('clang and ld.lld are required (or their -20 versions)')
    source = source or Path(__file__).with_suffix('.S')
    obj, image = directory/'cpu-id.o', directory/'cpu-id.Image'
    extra = ['-march=armv8.3-a', '-DCYBERT_STANDALONE_PAC=1'] if standalone_pac else []
    if va_layout:
        extra.append('-DCYBERT_VA_LAYOUT=1')
    subprocess.run([clang, '--target=aarch64-none-elf', *extra, '-c', str(source), '-o', str(obj)], check=True)
    subprocess.run([linker, '-Ttext=0x40000000', '-e', '_image_start', '--oformat=binary',
                    '-o', str(image), str(obj)], check=True)
    data = image.read_bytes()
    if len(data) < 64 or data[56:60] != b'ARMd' or struct.unpack_from('<Q', data, 16)[0] != len(data):
        raise RuntimeError('CPU ID guest did not produce a valid raw ARM64 Image')
    return image


def probe(qemu, cpu, image, standalone_pac=False, va_layout=False):
    command = [qemu, '-M', 'virt,gic-version=3', '-cpu', cpu, '-smp', '1', '-m', '128M',
               '-display', 'none', '-serial', 'stdio', '-monitor', 'none', '-no-reboot',
               '-nic', 'none', '-kernel', str(image)]
    try:
        result = subprocess.run(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, timeout=8, check=False)
        raw = result.stdout
        status = result.returncode
    except subprocess.TimeoutExpired as exc:
        # subprocess.run has already killed and reaped the guest.
        raw = exc.stdout or b''
        status = 'timeout after 8s'
    serial = raw.decode(errors='replace')
    info = {'cpu': cpu, 'status': status, 'serial': serial}
    try:
        info.update(describe(parse_registers(serial)))
    except ValueError as exc:
        info['error'] = str(exc)
    if standalone_pac:
        try:
            info['standalone_pac_roundtrip'] = parse_pac_roundtrip(serial)
        except ValueError as exc:
            info.update(standalone_pac_roundtrip='unconfirmed', standalone_pac_error=str(exc))
        info['standalone_pac_verified'] = (status == 0 and info.get('cpu_candidate') is True and
                                           info['standalone_pac_roundtrip'] == 'passed')
    if va_layout:
        try:
            info.update(parse_va_layout(serial))
            info['standalone_va_layout_completed'] = status == 0 and info.get('standalone_pac_verified') is True
        except ValueError as exc:
            info.update(standalone_va_layout_completed=False, standalone_va_layout_error=str(exc))
        info['va_layout_scope'] = 'Synthetic DA roundtrips, MMU disabled, fixed TTBR1 width; not XNU or mapped page tables'
    return info


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cpu', choices=CPU_MODELS, default='auto-pac')
    parser.add_argument('--standalone-pac', action='store_true',
                        help='Exercise synthetic PAC sign/authenticate round trips in an isolated QEMU guest')
    parser.add_argument('--va-layout', action='store_true', help='Compare synthetic DA mask overlap at TTBR0 widths 38 and 43, MMU off')
    parser.add_argument('--output', type=Path, help='Save JSON results to a new file (never overwrites)')
    args = parser.parse_args()
    if args.va_layout:
        args.standalone_pac = True
    if args.output and args.output.exists():
        parser.error('output already exists')
    qemu = shutil.which('qemu-system-aarch64')
    if not qemu:
        parser.error('qemu-system-aarch64 is not installed')
    available = subprocess.check_output([qemu, '-cpu', 'help'], text=True)
    version = subprocess.check_output([qemu, '--version'], text=True).splitlines()[0]
    names = {line.split()[0] for line in available.splitlines() if line.strip()}
    if args.cpu == 'auto-pac':
        select_cpu(args.cpu, available)  # clear error if none is available
        candidates = [c for c in PAC_CPU_MODELS if c in names]
    else:
        candidates = [select_cpu(args.cpu, available)]
    results = []
    with tempfile.TemporaryDirectory(prefix='cybert-cpu-id-') as temp:
        guest = build_guest(Path(temp), args.standalone_pac, args.va_layout)
        for cpu in candidates:
            results.append(probe(qemu, cpu, guest, args.standalone_pac, args.va_layout))
    chosen = next((r['cpu'] for r in results if r.get('cpu_candidate') and
                   (not args.standalone_pac or r.get('standalone_pac_verified')) and
                   (not args.va_layout or r.get('standalone_va_layout_completed'))), None)
    report = {'qemu_version': version, 'selected_compatible_candidate': chosen,
              'results': results, 'scope': ('CPU ID and standalone synthetic VA/PAC layout comparison; no XNU or mapped page tables'
                                            if args.va_layout else 'CPU ID and isolated synthetic PAC exercise; XNU and iOS not loaded'
                                            if args.standalone_pac else 'CPU ID only; XNU and iOS not loaded')}
    rendered = json.dumps(report, indent=2)+'\n'
    print(rendered, end='')
    if args.output:
        with args.output.open('x', encoding='utf-8') as f:
            f.write(rendered)
    if not any('registers' in r for r in results) or (args.cpu == 'auto-pac' and chosen is None):
        raise SystemExit('CPU ID probe did not confirm the requested compatibility')
    if args.standalone_pac and not any(r.get('standalone_pac_verified') for r in results):
        raise SystemExit('Standalone PAC roundtrip was not confirmed')
    if args.va_layout and not any(r.get('standalone_va_layout_completed') for r in results):
        raise SystemExit('Standalone VA layout comparison was not confirmed')


if __name__ == '__main__':
    main()
