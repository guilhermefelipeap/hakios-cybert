"""Read an existing QEMU -d int log. No guest launch or content modification.

Summaries are architectural evidence, not attribution to a particular PID.
Translation and permission faults can be normal VM events.
"""
import argparse
from collections import Counter
import json
from pathlib import Path
import re


START = re.compile(r'^Taking exception (\d+) \[([^]]+)\] on CPU (\d+)')
DIRECTION = re.compile(r'\.\.\.from EL(\d+) to EL(\d+)')
ESR = re.compile(r'\.\.\.with ESR (?:0x[\da-f]+/)?(0x[\da-f]+)', re.I)
ADDR = re.compile(r'\.\.\.with (FAR|ELR) (0x[\da-f]+)', re.I)
ABORTS = ('Data Abort', 'Instruction Abort', 'Prefetch Abort')


def events(lines):
    item = None
    for line in lines:
        start = START.match(line)
        if start:
            if item is not None:
                yield item
            item = {'kind': start[2], 'cpu': int(start[3])}
        elif item is not None:
            direction = DIRECTION.search(line)
            esr = ESR.search(line)
            addr = ADDR.search(line)
            if direction:
                item['from_el'], item['to_el'] = map(int, direction.groups())
            if esr:
                value = int(esr[1], 16)
                item['esr'] = f'0x{value:08x}'
                item['ec'] = f'0x{(value >> 26) & 0x3f:02x}'
                if item['kind'] in ABORTS:
                    item['fault_status'] = f'0x{value & 0x3f:02x}'
            if addr:
                item[addr[1].lower()] = addr[2]
    if item is not None:
        yield item


def audit(lines, limit=16):
    counts, statuses = Counter(), Counter()
    samples, explicit_pac, large_fars = [], [], []
    pac_count = far_count = total = 0
    for e in events(lines):
        total += 1
        direction = f"EL{e.get('from_el', '?')}->EL{e.get('to_el', '?')}"
        counts[(direction, e['kind'])] += 1
        if 'fault_status' in e:
            statuses[(direction, e['kind'], e['fault_status'])] += 1
        # Explicit labels/exception class only; an ordinary abort is not PAC proof.
        if re.search(r'Pointer Auth|PAC Fail|FPAC', e['kind'], re.I) or e.get('ec') == '0x1c':
            pac_count += 1
            if len(explicit_pac) < limit:
                explicit_pac.append(e)
        if e.get('from_el') == 0 and e.get('kind') in ('Instruction Abort', 'Prefetch Abort', 'Undefined Instruction'):
            if len(samples) < limit:
                samples.append(e)
        # A comparison heuristic, not a valid-address assertion or a PAC verdict.
        if e.get('from_el') == 0 and int(e.get('far', '0x0'), 16) >= 1 << 40:
            far_count += 1
            if len(large_fars) < limit:
                large_fars.append(e)
    return {'events': total,
            'exception_counts': [{'direction': d, 'kind': k, 'count': n} for (d,k),n in sorted(counts.items())],
            'abort_status_counts': [{'direction': d, 'kind': k, 'fault_status': s, 'count': n} for (d,k,s),n in sorted(statuses.items())],
            'explicit_pac_exception_count': pac_count, 'explicit_pac_samples': explicit_pac,
            'el0_instruction_abort_or_undefined_samples': samples,
            'el0_far_at_least_1tib_count': far_count, 'el0_far_at_least_1tib_samples': large_fars,
            'scope': 'Trace-only; no PID attribution, PAC verdict, or claim that large FAR is invalid'}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('trace', type=Path)
    args = parser.parse_args()
    with args.trace.open(errors='replace') as f:
        print(json.dumps(audit(f), indent=2))


if __name__ == '__main__':
    main()
