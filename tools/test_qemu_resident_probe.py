"""Host-only regressions for CPU choice and serial evidence classification."""
import unittest
import hashlib
import struct
import tempfile
from pathlib import Path
from inspect_ios27_kernel import inspect_kernel, read_xnup
from qemu_resident_probe import classify_panic, fips_evidence, pac_layout_observation, probe_output_ok, select_cpu, validate


class CpuTests(unittest.TestCase):
    def test_prefer_n2(self):
        self.assertEqual(select_cpu('auto-pac', 'Available CPUs:\n  cortex-a710\n  neoverse-n2\n  max\n'), 'neoverse-n2')

    def test_a710_fallback(self):
        self.assertEqual(select_cpu('auto-pac', '  cortex-a710\n  max\n'), 'cortex-a710')

    def test_no_unsafe_default(self):
        with self.assertRaises(ValueError):
            select_cpu('auto-pac', '  cortex-a76\n  max\n')

    def test_explicit_model(self):
        self.assertEqual(select_cpu('max', '  max\n'), 'max')
        with self.assertRaises(ValueError):
            select_cpu('neoverse-n2', '  max\n')


class EvidenceTests(unittest.TestCase):
    def test_pac_layout_marker(self):
        overlap = 'EL0-PAC-LAYOUT: OVERLAP-OBSERVED (synthetic DA)\n'
        no_overlap = 'EL0-PAC-LAYOUT: NO-OVERLAP-OBSERVED (synthetic DA)\n'
        self.assertIs(pac_layout_observation(overlap), True)
        self.assertIs(pac_layout_observation(no_overlap), False)
        self.assertIsNone(pac_layout_observation(overlap+no_overlap))
        self.assertIsNone(pac_layout_observation('EL0-PAC-PASS'))

    def test_cache_loader_missing_amfi(self):
        log = 'launchd_cache_loader\nabort: Unable to find AMFI\npanic(cpu 0): failed\n'
        self.assertIn('AMFI IOKit service absent', classify_panic(log))
    def test_fips_requires_integrity_and_final_success(self):
        log = ('FIPSPOST_USER [1] fipspost_run_post:107: PASSED: (32 ms) - fipspost_post_integrity\n'
               'FIPSPOST_USER [2] fipspost_post:229: all tests PASSED (564 ms)\n'
               'Returned from calling the FIPS_POST function in the corecrypto.dylib: result = true\n')
        self.assertEqual(fips_evidence(log), (True, 1, True, False))
        self.assertFalse(fips_evidence(log.replace('result = true', 'result = false'))[2])
        self.assertFalse(fips_evidence(log.replace('post_integrity', 'post_hmac'))[2])
        self.assertFalse(fips_evidence(log.splitlines()[0])[2])
    def test_varange_panic(self):
        line = 'panic(cpu 1 caller 0x1): vm_sanitize.c:643 Assertion failed: (ID_AA64MMFR2_EL1_VARANGE_MASK) == 0'
        self.assertIn('FEAT_LVA', classify_panic(line))
        self.assertIn('not a userland FIPS result', classify_panic(line))
        self.assertFalse(probe_output_ok('/bin/ps -ax', line))

    def test_other_panic(self):
        self.assertIn('Kernel panic', classify_panic('panic(cpu 2 caller 0x1): unknown'))
        self.assertIsNone(classify_panic('normal serial log'))

    def test_df(self):
        self.assertTrue(probe_output_ok('/bin/df', 'Filesystem  512-blocks\nroot_device  4265368 4244640\n'))
        self.assertFalse(probe_output_ok('/bin/df', 'Filesystem  512-blocks\n'))

    def test_ps_requires_real_table(self):
        self.assertTrue(probe_output_ok('/bin/ps -ax', '  PID TTY TIME CMD\n    1 ?? 0:00.01 /sbin/init\n'))
        self.assertFalse(probe_output_ok('/bin/ps -ax', '  PID TTY TIME CMD\n'))
        self.assertFalse(probe_output_ok('/bin/ps -ax', '2026 12 31 diagnostic\n'))
        self.assertFalse(probe_output_ok('/bin/ps -ax', '  PID TTY TIME CMD\n    1 ?? 0:00.01 init\n[exit status 1]\n'))


def macho(subtype=0, with_pac=False, pointer_format=7, imports_count=0, keys_size=80):
    fixups = b''
    if with_pac:
        segment = bytearray(152)
        struct.pack_into('<II16s', segment, 0, 0x19, 152, b'__DATA')
        struct.pack_into('<I', segment, 64, 1)
        struct.pack_into('<16s16s', segment, 72, b'__pac_keys', b'__DATA')
        struct.pack_into('<Q', segment, 72+40, keys_size)
        fixups = (struct.pack('<7I', 0, 28, 0, 0, imports_count, 0, 0) +
                  struct.pack('<2I', 1, 8) +
                  struct.pack('<IHHQIHH', 24, 0x4000, pointer_format, 0, 0, 1, 0))
        commands = bytes(segment) + struct.pack('<4I', 0x80000034, 16, 32+152+16, len(fixups))
        ncmds = 2
    else:
        commands = b''
        ncmds = 0
    return struct.pack('<8I', 0xFEEDFACF, 0x0100000C, subtype, 2, ncmds, len(commands), 0, 0) + commands + fixups


def xnup(*items, terminator=True):
    body = b''.join(struct.pack('<16sII', name, len(value), 0) + value + b'\0'*(-len(value)%16)
                    for name, value in items)
    if terminator:
        body += bytes(24)
    return struct.pack('<4sI', b'XNUP', len(body)) + body


class InputEvidenceTests(unittest.TestCase):
    def test_arm64_metadata(self):
        info = inspect_kernel(macho())
        self.assertEqual(info['architecture'], 'ARM64')
        self.assertFalse(info['native_pac_metadata_present'])
        self.assertFalse(info['runtime_pac_verified'])

    def test_arm64e_metadata_not_runtime_proof(self):
        info = inspect_kernel(macho(0x80000002, True))
        self.assertEqual(info['architecture'], 'ARM64e')
        self.assertTrue(info['pac_keys_section'])
        self.assertTrue(info['chained_fixups_command'])
        self.assertTrue(info['native_pac_metadata_present'])
        self.assertTrue(info['loader_pac_metadata_candidate'])
        self.assertEqual(info['chained_fixups_metadata']['pointer_formats'], [7])
        self.assertFalse(info['runtime_pac_verified'])

    def test_unsupported_loader_format(self):
        for data in (macho(2, True, pointer_format=1), macho(2, True, imports_count=1), macho(2, True, keys_size=8)):
            self.assertFalse(inspect_kernel(data)['loader_pac_metadata_candidate'])

    def test_invalid_chain_start(self):
        for page_start in (0x4000, 0x8000, 0x8001):
            data = bytearray(macho(2, True))
            struct.pack_into('<H', data, len(data)-2, page_start)
            with self.assertRaises(ValueError):
                inspect_kernel(data)

    def test_truncated_macho(self):
        with self.assertRaises(ValueError):
            inspect_kernel(macho(2, True)[:-1])

    def test_payload_entries(self):
        data = xnup((b'kernel', macho()), (b'rdres', b'1000\0'))
        self.assertEqual(read_xnup(data)[b'kernel'], macho())
        with self.assertRaises(ValueError):
            read_xnup(xnup((b'kernel', b'a'), (b'kernel', b'b')))
        with self.assertRaises(ValueError):
            read_xnup(xnup((b'kernel', b'a'), terminator=False))

    def test_stage_contains_exact_verified_payload(self):
        with tempfile.TemporaryDirectory() as directory:
            p = Path(directory)
            system = p/'system-min.apfs'
            apfs = bytearray(4096)
            apfs[32:36] = b'NXSB'
            struct.pack_into('<IQ', apfs, 36, 4096, 1)
            system.write_bytes(apfs)
            (p/'system-min.sha256').write_text(hashlib.sha256(apfs).hexdigest())
            bootstrap = b'bootstrap fixture'
            (p/'bootstrap.apfs').write_bytes(bootstrap)
            payload = xnup((b'kernel', macho()), (b'rdres', b'1000\0'), (b'ramdisk', bootstrap))
            (p/'payload.bin').write_bytes(payload)
            stage = p/'loader/mt6897/build/stage1.qemu'
            stage.parent.mkdir(parents=True)
            header = bytes(56)+b'ARMd'+bytes(4)
            stage.write_bytes(header+payload)
            size, path, ev = validate(system, p)
            self.assertEqual((size, path), (4096, stage))
            self.assertEqual(ev['payload_sha256'], hashlib.sha256(payload).hexdigest())
            stage.write_bytes(header+payload[:-1]+b'x')
            with self.assertRaisesRegex(ValueError, 'exact validated XNUP'):
                validate(system, p)


if __name__ == '__main__':
    unittest.main()
