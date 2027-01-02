import unittest

from audit_qemu_exception_trace import audit


class TraceAuditTests(unittest.TestCase):
    def test_normal_abort_is_not_pac_failure(self):
        result = audit('''Taking exception 4 [Data Abort] on CPU 1
...from EL0 to EL1
...with ESR 0x24/0x92000007
...with FAR 0x100765aac
...with ELR 0x18e6bbf60
Taking exception 4 [Data Abort] on CPU 1
...from EL0 to EL1
...with ESR 0x24/0x92000004
...with FAR 0x601fc070c30
...with ELR 0x18e6bf170
'''.splitlines())
        self.assertEqual(result['events'], 2)
        self.assertEqual(result['explicit_pac_exception_count'], 0)
        self.assertEqual(result['el0_far_at_least_1tib_count'], 1)
        self.assertEqual(result['el0_far_at_least_1tib_samples'][0]['fault_status'], '0x04')

    def test_explicit_pac_and_instruction_fault(self):
        result = audit('''Taking exception 23 [PAC Fail] on CPU 2
...from EL0 to EL1
...with ESR 0x1c/0x72000000
Taking exception 3 [Instruction Abort] on CPU 3
...from EL0 to EL1
...with ESR 0x20/0x82000004
...with FAR 0x2
...with ELR 0x2
'''.splitlines())
        self.assertEqual(result['explicit_pac_exception_count'], 1)
        self.assertEqual(len(result['el0_instruction_abort_or_undefined_samples']), 1)

    def test_qemu_prefetch_abort_label(self):
        result = audit('''Taking exception 3 [Prefetch Abort] on CPU 1
...from EL0 to EL1
...with ESR 0x20/0x82000007
...with FAR 0x18e6bf170
...with ELR 0x18e6bf170
'''.splitlines())
        self.assertEqual(result['abort_status_counts'][0]['fault_status'], '0x07')
        self.assertEqual(len(result['el0_instruction_abort_or_undefined_samples']), 1)


if __name__ == '__main__':
    unittest.main()
