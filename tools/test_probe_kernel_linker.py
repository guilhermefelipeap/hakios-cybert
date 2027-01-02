import unittest
from probe_kernel_linker import format7_candidate


class KernelLinkTests(unittest.TestCase):
    def test_accept_only_kernel_format_executable(self):
        m = {'architecture':'ARM64e', 'chained_fixups_command':True,
             'chained_fixups_metadata':{'loader_chain_format_candidate':True}}
        self.assertTrue(format7_candidate(m, {'file_type':'MH_EXECUTE'}))
        self.assertFalse(format7_candidate(m, {'file_type':'MH_KEXT_BUNDLE'}))
        self.assertFalse(format7_candidate(m, {'file_type':'MH_FILESET'}))

    def test_userland_format_does_not_pass(self):
        m = {'architecture':'ARM64e', 'chained_fixups_command':True,
             'chained_fixups_metadata':{'pointer_formats':[12], 'loader_chain_format_candidate':False}}
        self.assertFalse(format7_candidate(m, {'file_type':'MH_EXECUTE'}))
        self.assertFalse(format7_candidate({}, {'file_type':'MH_EXECUTE'}))


if __name__ == '__main__':
    unittest.main()
