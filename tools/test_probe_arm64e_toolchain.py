import struct
import unittest
from pathlib import Path
from unittest.mock import patch

from probe_arm64e_toolchain import object_metadata, invocation_path, report_toolchain


def synthetic_object(subtype=2, reltype=11, reloff=None):
    cmdsize = 72+80
    start_reloc = 32+cmdsize
    segment = struct.pack('<II16sQQQQIIII', 0x19, cmdsize, b'__DATA', 0, 8, 0, 0, 3, 3, 1, 0)
    section = struct.pack('<16s16sQQ8I', b'__data', b'__DATA', 0, 8, 0, 3,
                          start_reloc if reloff is None else reloff, 1, 0, 0, 0, 0)
    header = struct.pack('<8I', 0xFEEDFACF, 0x0100000C, subtype, 1, 1, cmdsize, 0, 0)
    return header+segment+section+struct.pack('<II', 0, reltype << 28)


class ToolchainTests(unittest.TestCase):
    def test_authenticated_relocation(self):
        result = object_metadata(synthetic_object())
        self.assertEqual(result['architecture'], 'ARM64e')
        self.assertEqual(result['authenticated_pointer_relocations'], 1)

    def test_plain_control(self):
        result = object_metadata(synthetic_object(0, 0))
        self.assertEqual(result['architecture'], 'ARM64')
        self.assertEqual(result['authenticated_pointer_relocations'], 0)

    def test_relocation_bounds(self):
        for value in (synthetic_object(reloff=99999), synthetic_object()[:-1]):
            with self.assertRaises(ValueError):
                object_metadata(value)

    def test_non_object(self):
        data = bytearray(synthetic_object())
        struct.pack_into('<I', data, 12, 2)
        with self.assertRaises(ValueError):
            object_metadata(data)

    def test_wrapper_path_keeps_invocation_directory(self):
        wrapper = Path('fixture')/'host'/'bin'/'xnu-clang'
        with patch.object(Path, 'resolve', side_effect=AssertionError('must not resolve wrapper symlink')):
            path = invocation_path(wrapper)
        self.assertEqual(path.parts[-3:], ('host', 'bin', 'xnu-clang'))
        self.assertTrue(path.is_absolute())

    def test_failed_compiles_do_not_link_and_wrapper_is_preserved(self):
        wrapper = invocation_path('fixture/host/bin/xnu-clang')
        with patch('probe_arm64e_toolchain.alternate_candidates', return_value=[]), \
             patch('probe_arm64e_toolchain.run_command', return_value={'status': 1, 'diagnostic': 'fixture'}) as run:
            result = report_toolchain(invocation_path('fixture/llvm/bin'), wrapper)
        calls = [call.args[0] for call in run.call_args_list]
        self.assertEqual(sum(command[0] == wrapper for command in calls), 2)
        self.assertEqual(len(result['experiments']), 6)
        self.assertTrue(all('link' not in e for e in result['experiments']))
        self.assertFalse(result['kernel_linker_verified'])


if __name__ == '__main__':
    unittest.main()
