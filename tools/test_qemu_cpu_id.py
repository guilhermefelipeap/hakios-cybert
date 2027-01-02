"""Host regressions for the bare-metal QEMU CPU ID transcript."""
import unittest
from qemu_cpu_id import BEGIN, END, PAC_BEGIN, PAC_END, REGISTERS, parse_registers, describe, parse_pac_roundtrip, parse_va_layout


def transcript(mmfr2=0, isar1=0, isar2=0, el=4):
    values = (el, 0x410FD493, 0x22200101125, mmfr2, isar1, isar2)
    return '\n'.join([BEGIN, *(f'{k}={v:016x}' for k, v in zip(REGISTERS, values)), END])+'\n'


class CpuIDTests(unittest.TestCase):
    def test_va_layout_comparison(self):
        log = transcript()+f'{PAC_BEGIN}\nCYBERT PAC ROUNDTRIP OK\n{PAC_END}\n'
        frame = 'CYBERT VA LAYOUT BEGIN\nCYBERT VA38 OVERLAP\nCYBERT VA43 NO-OVERLAP\nCYBERT VA LAYOUT END\n'
        self.assertEqual(parse_va_layout(log+frame), {'va38_overlap_observed': True, 'va43_overlap_observed': False})
        for bad in (frame, log+frame*2, log+frame.replace('CYBERT VA43 NO-OVERLAP','CYBERT VA LAYOUT FAILED')):
            with self.assertRaises(ValueError):
                parse_va_layout(bad)
    def test_n2_like_candidate(self):
        # Register values from the model's declared features, not a live run.
        report = describe(parse_registers(transcript(0x1221011112101011, 0x0011111101211052)))
        self.assertEqual(report['varange'], 0)
        self.assertEqual(report['apa'], 5)
        self.assertTrue(report['cpu_candidate'])
        self.assertFalse(report['runtime_pac_verified'])

    def test_varange_mismatch(self):
        report = describe(parse_registers(transcript(1 << 16, 1 << 4)))
        self.assertFalse(report['varange_matches_xnu_assertion'])
        self.assertTrue(report['address_pac_advertised'])
        self.assertFalse(report['cpu_candidate'])

    def test_a76_like_without_pac(self):
        report = describe(parse_registers(transcript(0x1011, 0x100001)))
        self.assertTrue(report['varange_matches_xnu_assertion'])
        self.assertFalse(report['address_pac_advertised'])

    def test_other_pac_encodings(self):
        self.assertTrue(describe(parse_registers(transcript(isar1=2 << 8)))['cpu_candidate'])
        self.assertTrue(describe(parse_registers(transcript(isar2=3 << 12)))['cpu_candidate'])
        self.assertFalse(describe(parse_registers(transcript(isar1=15 << 4)))['cpu_candidate'])

    def test_incomplete_or_repeated_frame(self):
        for bad in (transcript().replace(END, ''), transcript()*2,
                    transcript().replace(BEGIN, END), transcript(el=0)):
            with self.subTest(bad=bad):
                with self.assertRaises(ValueError):
                    parse_registers(bad)

    def test_missing_duplicate_and_truncated_register(self):
        line = 'CurrentEL=0000000000000004\n'
        for bad in (transcript().replace(line, ''), transcript().replace(line, line*2),
                    transcript().replace(line, 'CurrentEL=4\n')):
            with self.subTest(bad=bad):
                with self.assertRaises(ValueError):
                    parse_registers(bad)

    def test_serial_crlf_and_diagnostics_outside(self):
        output = 'QEMU startup\r\n'+transcript().replace('\n', '\r\n')+'QEMU stopped\r\n'
        self.assertEqual(parse_registers(output)['CurrentEL'], 4)

    def test_standalone_pac_outcomes(self):
        for message, expected in (('ROUNDTRIP OK', 'passed'), ('ROUNDTRIP FAILED', 'failed'),
                                  ('UNSUPPORTED CONTEXT', 'unsupported')):
            output = transcript() + f'{PAC_BEGIN}\nCYBERT PAC {message}\n{PAC_END}\n'
            self.assertEqual(parse_pac_roundtrip(output), expected)

    def test_pac_frame_fails_closed(self):
        complete = f'{PAC_BEGIN}\nCYBERT PAC ROUNDTRIP OK\n{PAC_END}\n'
        for bad in (transcript(), transcript()+complete[:-len(PAC_END)-1], complete+transcript(),
                    transcript()+complete*2, transcript()+complete.replace('ROUNDTRIP OK','ROUNDTRIP MAYBE'),
                    transcript()+complete.replace(PAC_END,'extra\n'+PAC_END)):
            with self.subTest(bad=bad):
                with self.assertRaises(ValueError):
                    parse_pac_roundtrip(bad)


if __name__ == '__main__':
    unittest.main()
