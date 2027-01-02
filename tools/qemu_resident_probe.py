"""Run the existing Stage1 userland probe with file-backed QEMU RAM.

QEMU virt only: the previous 6 GiB test observed XNU's window at 0xf4000000.
This runner does not touch Android, device storage, or the original APFS.
"""
import argparse
import hashlib
import json
import re
import shutil
import socket
import struct
import subprocess
import tempfile
import time
from pathlib import Path
from inspect_ios27_kernel import inspect_kernel, read_xnup

RAM_BASE = 0x40000000
RAM_SIZE = 6 << 30
RESIDENT = 0xFC000000
WINDOW_END = 0x1C0000000
PAC_CPU_MODELS = ('neoverse-n2', 'cortex-a710')
CPU_MODELS = ('cortex-a76', 'max', *PAC_CPU_MODELS, 'auto-pac')


def select_cpu(requested, available):
    # QEMU -cpu help lists model names as the first field on each line.
    names = {line.split()[0] for line in available.splitlines() if line.strip()}
    if requested == 'auto-pac':
        for candidate in PAC_CPU_MODELS:
            if candidate in names:
                return candidate
        raise ValueError('Neither neoverse-n2 nor cortex-a710 is advertised by this QEMU; use QEMU 8.2+ with one of these models. No fallback to max or A76.')
    if requested not in names:
        raise ValueError(f'QEMU does not advertise CPU model {requested}')
    return requested


def classify_panic(log):
    if 'Unable to find AMFI' in log and 'launchd_cache_loader' in log:
        return 'Required AMFI IOKit service absent; original cache signature validation did not complete.'
    if re.search(r'panic\([^\r\n]*vm_sanitize\.c:.*ID_AA64MMFR2_EL1_VARANGE_MASK', log):
        return 'CPU feature mismatch: XNU vm_sanitize rejects FEAT_LVA (VARANGE); not a userland FIPS result.'
    if 'panic(' in log:
        return 'Kernel panic; inspect the first panic and its saved state.'
    return None


def fips_evidence(log):
    passed = set(re.findall(r'(?m)^FIPSPOST_USER .*PASSED:.* - (fipspost_post_\w+)', log))
    integrity = 'fipspost_post_integrity' in passed
    all_passed = bool(re.search(r'(?m)^FIPSPOST_USER .*all tests PASSED', log))
    returned_true = bool(re.search(r'Returned from calling the FIPS_POST function .*result\s*=\s*true', log))
    failure = bool(re.search(r'FIPS_POST failed|FIPS.*(?:integrity|self.test).*fail|(?m:^FIPSPOST_USER .*FAILED:)|result\s*=\s*false', log, re.I))
    return integrity, len(passed), integrity and all_passed and returned_true and not failure, failure


def probe_output_ok(probe, output):
    if re.search(r'\[(?:killed by signal|exit status|could not run)|panic\(', output):
        return False
    if probe == '/bin/df':
        return bool(re.search(r'(?im)^Filesystem\s+', output) and
                    re.search(r'(?m)^root_device\s+\d+', output))
    if probe in ('/bin/ps', '/bin/ps -ax'):
        return bool(re.search(r'(?im)^\s*PID\s+', output) and
                    re.search(r'(?m)^\s*\d+\s+\S+\s+\S+\s+\S+', output))
    return False


def validate(system, attempt):
    size = system.stat().st_size
    with system.open('rb') as f:
        h = f.read(48)
    if h[32:36] != b'NXSB' or struct.unpack_from('<IQ', h, 36)[0] * struct.unpack_from('<IQ', h, 36)[1] != size:
        raise ValueError('Invalid APFS geometry')
    if RESIDENT + size + (768 << 20) > WINDOW_END:
        raise ValueError('APFS does not fit previous QEMU window')
    manifest = system.with_name('system-min.sha256').read_text().split()[0]
    with system.open('rb') as f:
        if hashlib.file_digest(f, 'sha256').hexdigest() != manifest:
            raise ValueError('System APFS hash mismatch')
    payload = (attempt / 'payload.bin').read_bytes()
    items = read_xnup(payload)
    if int(items[b'rdres'].rstrip(b'\0'), 16) != size:
        raise ValueError('Payload resident size does not match APFS')
    if hashlib.sha256(items[b'ramdisk']).digest() != hashlib.sha256((attempt/'bootstrap.apfs').read_bytes()).digest():
        raise ValueError('Bootstrap APFS does not match payload')
    stage = attempt/'loader/mt6897/build/stage1.qemu'
    stage_bytes = stage.read_bytes()
    if stage_bytes[56:60] != b'ARMd':
        raise ValueError('Invalid Stage1 image')
    if payload not in stage_bytes:
        raise ValueError('Stage1 does not contain the exact validated XNUP payload')
    kernel_info = inspect_kernel(items[b'kernel'])
    evidence = {'kernel': kernel_info, 'system_sha256': manifest,
                'payload_sha256': hashlib.sha256(payload).hexdigest(),
                'stage1_sha256': hashlib.sha256(stage_bytes).hexdigest()}
    print(f'Embedded kernel: {kernel_info["architecture"]}, __pac_keys={kernel_info["pac_keys_section"]}, chained fixups={kernel_info["chained_fixups_command"]}')
    print('Runtime PAC is not established by CPU choice or Mach-O metadata.')
    return size, stage, evidence


def qmp_call(stream, command, **arguments):
    stream.write(json.dumps({'execute': command, 'arguments': arguments}).encode()+b'\n')
    stream.flush()
    while True:
        line = stream.readline()
        if not line:
            raise RuntimeError('QMP connection closed')
        msg = json.loads(line)
        if 'error' in msg:
            raise RuntimeError(f'{command}: {msg["error"]}')
        if 'return' in msg:
            return msg['return']


def run(system, attempt, size, stage, seconds, cpu='cortex-a76', evidence=None, exception_trace=False):
    version = subprocess.check_output(['qemu-system-aarch64', '--version'], text=True)
    available = subprocess.check_output(['qemu-system-aarch64', '-cpu', 'help'], text=True)
    cpu = select_cpu(cpu, available)
    out = Path(tempfile.mkdtemp(prefix='qemu-resident-', dir=attempt.parent))
    print(f'QEMU evidence directory: {out}', flush=True)
    print(f'QEMU CPU model: {cpu}', flush=True)
    (out/'qemu-version.txt').write_text(version)
    (out/'qemu-cpu-model.txt').write_text(cpu+'\n')
    if evidence is not None:
        (out/'input-evidence.json').write_text(json.dumps(evidence, indent=2)+'\n')
    shutil.copy2(attempt/'probes.txt', out/'probes.txt')
    ram = out/'guest-ram.bin'
    try:
        # Sparse RAM file; the APFS occupies only its designated guest range.
        with ram.open('xb') as dest, system.open('rb') as src:
            dest.truncate(RAM_SIZE)
            dest.seek(RESIDENT-RAM_BASE)
            shutil.copyfileobj(src, dest, 8 << 20)
            dest.flush()
        print('Resident APFS prepared in file-backed guest RAM. Starting QEMU paused...', flush=True)
        cmd = ['qemu-system-aarch64', '-M', 'virt,gic-version=3,memory-backend=ram',
               '-object', 'memory-backend-file,id=ram,size=6G,mem-path=guest-ram.bin,share=on,prealloc=off',
               '-cpu', cpu, '-smp', '8', '-m', '6G', '-display', 'none', '-device', 'ramfb',
               '-global', 'virtio-mmio.force-legacy=false', '-device', 'virtio-keyboard-device',
               '-device', 'virtio-tablet-device', '-serial', 'file:serial.log', '-monitor', 'none',
               '-qmp', 'unix:qmp.sock,server=on,wait=off', '-S', '-no-reboot', '-nic', 'none', '-kernel', str(stage)]
        trace = out/'qemu-exceptions.log'
        if exception_trace:
            # Architecture exception events only, never register/key dumps or
            # instruction tracing. Stop the experiment if the log grows large.
            cmd += ['-d', 'int', '-D', str(trace)]
        with (out/'qemu-startup.log').open('wb') as errors:
            proc = subprocess.Popen(cmd, cwd=out, stdin=subprocess.DEVNULL, stdout=errors, stderr=errors)
            try:
                deadline = time.monotonic()+60
                with socket.socket(socket.AF_UNIX) as sock:
                    sock.settimeout(10)
                    # Address the socket via its absolute path from the host.
                    while True:
                        try:
                            sock.connect(str(out/'qmp.sock'))
                            break
                        except (FileNotFoundError, ConnectionRefusedError):
                            if proc.poll() is not None or time.monotonic() >= deadline:
                                raise RuntimeError(f'QEMU startup did not reach QMP; see {out}/qemu-startup.log')
                            time.sleep(.25)
                    with sock.makefile('rwb') as stream:
                        greeting = json.loads(stream.readline())
                        if 'QMP' not in greeting:
                            raise RuntimeError('Invalid QMP greeting')
                        qmp_call(stream, 'qmp_capabilities')
                        status = qmp_call(stream, 'query-status')
                        if status.get('running'):
                            raise RuntimeError('QEMU is not paused')
                        commands = {c['name'] for c in qmp_call(stream, 'query-commands')}
                        if 'pmemsave' not in commands:
                            raise RuntimeError('QEMU lacks physical memory readback')
                        # This is the installed emulator's feature declaration,
                        # not proof that the guest XNU enables or uses PAC.
                        if 'query-cpu-model-expansion' in commands:
                            try:
                                expansion = qmp_call(stream, 'query-cpu-model-expansion',
                                                     type='full', model={'name': cpu})
                            except RuntimeError as exc:
                                (out/'qemu-cpu-expansion-error.txt').write_text(str(exc)+'\n')
                            else:
                                (out/'qemu-cpu-expansion.json').write_text(json.dumps(expansion, indent=2)+'\n')
                                pauth = expansion.get('model', {}).get('props', {}).get('pauth', 'not reported')
                                print(f'QEMU CPU PAUTH declaration: {pauth} (guest PAC unverified)', flush=True)
                        for i, offset in enumerate((0, (size//2)&~4095, size-4096)):
                            name = f'check-{i}.bin'
                            qmp_call(stream, 'pmemsave', val=RESIDENT+offset, size=4096, filename=name)
                            with system.open('rb') as src:
                                src.seek(offset)
                                expected = src.read(4096)
                            if (out/name).read_bytes() != expected:
                                raise RuntimeError(f'Guest APFS memory mismatch at offset {offset:#x}; CPU not started')
                        print('QMP ready: APFS head, middle and tail match guest physical RAM.', flush=True)
                        qmp_call(stream, 'cont')
                        print('CPU released; collecting serial output...', flush=True)
                        end = time.monotonic()+seconds
                        position = 0
                        previous = b''
                        while proc.poll() is None and time.monotonic() < end:
                            if exception_trace and trace.exists() and trace.stat().st_size > 128 << 20:
                                print('Exception trace exceeded 128 MiB; stopping diagnostic run.', flush=True)
                                break
                            serial = out/'serial.log'
                            if serial.exists():
                                with serial.open('rb') as f:
                                    f.seek(position)
                                    data = f.read()
                                    position = f.tell()
                                if data:
                                    print(data.decode(errors='replace'), end='', flush=True)
                                combined = previous + data
                                previous = combined[-64:]
                                if b'=== init: done ===' in combined or b'panic(' in combined:
                                    # Give serial a short drain interval for the panic report.
                                    time.sleep(2)
                                    break
                            time.sleep(.25)
                        print(f'QEMU process status: {proc.poll()}; serial evidence: {out}/serial.log', flush=True)
            finally:
                if proc.poll() is None:
                    proc.terminate()
                    try:
                        proc.wait(timeout=10)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        proc.wait()
    finally:
        # Only the temporary RAM backing file created in this unique run.
        if ram.exists():
            ram.unlink()
    if exception_trace and trace.exists():
        # Preserve complete trace; only report the last relevant exception blocks.
        from collections import deque
        selected = deque(maxlen=40)
        block = []
        def keep(lines):
            if lines and re.search(r'Data Abort|Instruction Abort|Undefined Instruction|Pointer Auth|PAC Fail|FPAC', lines[0], re.I):
                selected.append(''.join(lines))
        with trace.open(errors='replace') as f:
            for line in f:
                if line.startswith('Taking exception'):
                    keep(block)
                    block = [line]
                elif block and len(block) < 12:
                    block.append(line)
        keep(block)
        report = ''.join(selected)
        (out/'exception-summary.txt').write_text(report)
        print(f'Exception trace: {trace} ({trace.stat().st_size} bytes)')
        print(f'Last relevant exception blocks: {out}/exception-summary.txt')
        print(report or 'No matching exception blocks; inspect the full trace.')
    return out


def pac_layout_observation(section):
    observed = bool(re.search(r'^EL0-PAC-LAYOUT: OVERLAP-OBSERVED \(synthetic DA\)\s*$', section, re.M))
    absent = bool(re.search(r'^EL0-PAC-LAYOUT: NO-OVERLAP-OBSERVED \(synthetic DA\)\s*$', section, re.M))
    return observed if observed != absent else None


def assess(out, launchd=False, el0_pac_probe=False):
    log = (out/'serial.log').read_text(errors='replace') if (out/'serial.log').exists() else ''
    markers = ('STAGE1 HANDOFF READY', 'phys window f4000000 size cc000000, claim status 0',
               'it is the root (md0), the payload ramdisk is md1', '=== init: process 1, started as /hakios/sbin/init ===')
    for marker in markers:
        print(f'{marker}: {marker in log}')
    success = []
    requested = []
    for probe in (out/'probes.txt').read_text().splitlines():
        if probe not in ('/bin/df', '/bin/ps', '/bin/ps -ax'):
            continue
        requested.append(probe)
        m = re.search(r'(?m)^\$ '+re.escape(probe)+r'\s*\n([\s\S]*?)(?=^\$ |^=== init: done ===|\Z)', log)
        ok = m is not None and probe_output_ok(probe, m[1])
        print(f'{probe}: {"positive output" if ok else "not confirmed"}')
        if ok:
            success.append(probe)
    userland = all(m in log for m in markers) and bool(success)
    all_probes = bool(requested) and set(requested) == set(success)
    print(f'All requested baseline commands confirmed: {all_probes}')
    panic_reason = classify_panic(log)
    if panic_reason:
        print(panic_reason)
    if el0_pac_probe:
        section = re.search(r'(?m)^\$ /hakios/bin/el0-pac\s*\n([\s\S]*?)(?=^\$ |^=== init: done ===|\Z)', log)
        probe_ok = bool(section and 'EL0-PAC-PASS (IA/IB/DA/DB across 128 getpid calls)' in section[1] and
                        not re.search(r'EL0-PAC-FAIL|\[killed by signal|\[exit status|panic\(', section[1]))
        result = {'synthetic_el0_pac_probe_passed': probe_ok,
                   'synthetic_da_mask_overlap_observed': pac_layout_observation(section[1]) if probe_ok else None,
                  'original_userland_commands_confirmed': all_probes,
                  'panic_observed': bool(panic_reason),
                   'scope': 'Synthetic PAC roundtrip and mask overlap observation only; no dyld or security compatibility verdict'}
        (out/'el0-pac-result.json').write_text(json.dumps(result, indent=2)+'\n')
        print(json.dumps(result, indent=2))
        if not probe_ok or panic_reason:
            raise SystemExit('Synthetic EL0 PAC probe did not pass cleanly.')
        return
    if launchd:
        # The bootstrap prints the exec command before calling execve. That
        # proves an attempt, not a successful transfer or completed boot.
        command = '$ exec /sbin/launchd.darwin'
        tail = log.split(command, 1)[1] if command in log else ''
        ignition = 'Darwin Ignition Sequence Version' in tail or 'libignition: 1:' in tail
        main_started = bool(re.search(r'com\.apple\.xpc\.launchd\|.*(?:hello, launchd UUID:|Darwin Bootstrapper Version)', tail))
        tasks = list(dict.fromkeys(re.findall(r'\(([^()]+)\) <Notice>: Doing boot task', tail)))
        task_failure = re.findall(r'Boot task failed: ([^\r\n]+)', tail)
        early = bool(re.search(r'early boot complete', tail, re.I))
        failed = bool(re.search(r'(?m)^/sbin/launchd\.darwin: |^=== init: done ===|pid 1 exited|panic\(', tail))
        print(f'Baseline real userland output: {userland}')
        print(f'PID 1 exec request: {command in log}')
        print(f'Apple ignition output after exec: {ignition}')
        print(f'Original launchd main entered: {main_started}')
        print(f'Observed launchd boot tasks: {", ".join(tasks) or "none"}')
        if 'Skipping fsck on OS container' in tail:
            print('Filesystem check: the original fsck skipped the OS container (not a successful integrity check).')
        if 'fips' in tasks:
            integrity, count, fips_ok, fips_failure = fips_evidence(tail)
            print(f'FIPS POST: {count} distinct passed test lines; integrity passed: {integrity}; full success reported: {fips_ok} (not certification)')
            if fips_failure:
                print('FIPS self-test failure reported; preserve the original integrity check.')
        if task_failure:
            print(f'Last reported boot task failure: {task_failure[-1]}')
        print(f'Early boot completion marker: {early}')
        print(f'Failure or return from exec: {failed}')
        if not (userland and all_probes and command in log and early) or failed or panic_reason:
            raise SystemExit('Launchd early boot NOT confirmed; inspect serial.log for the next dependency.')
        print('Launchd early-boot marker observed; not a complete iOS boot or phone installation.')
        return
    if not userland or 'panic(' in log:
        raise SystemExit('Real userland execution NOT confirmed; examine serial and startup logs.')
    print('Real iOS userland command output confirmed; no complete iOS boot or phone write.')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('system', type=Path)
    parser.add_argument('attempt', type=Path)
    parser.add_argument('--seconds', type=int, default=300)
    parser.add_argument('--launchd', action='store_true', help='Assess explicit PID 1 handoff only after the baseline probe')
    parser.add_argument('--el0-pac-probe', action='store_true', help='Assess the separate synthetic static Mach-O probe')
    parser.add_argument('--cpu', choices=CPU_MODELS, default='cortex-a76',
                        help='Known baseline, max, or PAC-capable model selection from installed QEMU')
    parser.add_argument('--exception-trace', action='store_true', help='Collect QEMU architectural exception events (bounded diagnostic run)')
    args = parser.parse_args()
    if args.launchd and args.el0_pac_probe:
        parser.error('choose either launchd or synthetic EL0 PAC assessment')
    if not 1 <= args.seconds <= 900:
        parser.error('seconds must be 1..900')
    system, attempt = args.system.resolve(), args.attempt.resolve()
    size, stage, evidence = validate(system, attempt)
    assess(run(system, attempt, size, stage, args.seconds, cpu=args.cpu, evidence=evidence,
               exception_trace=args.exception_trace), launchd=args.launchd, el0_pac_probe=args.el0_pac_probe)
