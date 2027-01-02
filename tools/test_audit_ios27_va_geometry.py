import tempfile
import unittest
from pathlib import Path
import struct

from audit_ios27_va_geometry import compiled_geometry, context, geometry, inventory, root_consumers


class GeometryTests(unittest.TestCase):
    def test_linked_data_symbols_only(self):
        raw = bytearray(0x300)
        strings = b'\0_gT0Sz\0_gT1Sz\0'
        commands = struct.pack('<II16sQQQQiiII', 0x19,72,b'__DATA',0x1000,0x300,0,0x300,3,3,0,0)
        commands += struct.pack('<6I',2,24,0x220,2,0x260,len(strings))
        raw[:32] = struct.pack('<8I',0xfeedfacf,0x0100000c,2,2,2,len(commands),0,0)
        raw[32:32+len(commands)] = commands
        struct.pack_into('<2Q',raw,0x200,26,26)
        struct.pack_into('<IBBHQ',raw,0x220,1,0xf,1,0,0x1200)
        struct.pack_into('<IBBHQ',raw,0x230,8,0xf,1,0,0x1208)
        raw[0x260:0x260+len(strings)] = strings
        report = compiled_geometry(raw)
        self.assertEqual(report['linked_initial_values'], {'gT0Sz':26,'gT1Sz':26})
        self.assertIn('arm64_root_pgtable_level',report['missing'])
        with self.assertRaises(ValueError):
            compiled_geometry(raw[:100])

    def test_root_consumers_excludes_sptm(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            arm = root/'osfmk/arm64'
            (arm/'sptm').mkdir(parents=True)
            (arm/'pmap.c').write_text('int n = arm64_root_pgtable_num_ttes;\n#define HAS_ARM_INDEPENDENT_TNSZ 1\n')
            (arm/'sptm/pmap.c').write_text('int n = arm64_root_pgtable_level;\n')
            report = root_consumers(root)['groups']
            self.assertEqual(len(report['root_geometry_consumers']),1)
            self.assertEqual(len(report['feature_definitions']),1)
    def test_16k_reference_shape(self):
        g = geometry((2 << 14) | 26)
        self.assertEqual(g['ttbr0_va_bits'], 38)
        self.assertEqual(g['packed_field_bits'], 43)
        self.assertEqual(g['field_bits_above_va'], '0x7c000000000')
        self.assertEqual(g['reference_table_shape']['root_entries'], 4)
        self.assertEqual(g['hypothetical_field_width_table_shape']['root_entries'], 128)
        self.assertTrue(g['reference_only_not_live'])

    def test_exact_source_matches_and_sptm_ignored(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            arm = root/'osfmk/arm64'
            (arm/'sptm').mkdir(parents=True)
            (arm/'proc_reg.h').write_text('#define T0SZ_BOOT 26\n#define TCR_TG0_16K (2<<14)\n')
            (arm/'sptm/pmap.c').write_text('#define T0SZ_BOOT 10\n')
            out = inventory(root, 1)
            self.assertEqual(out['total_matches']['ttbr0_size_and_granule'], 2)
            self.assertTrue(out['truncated']['ttbr0_size_and_granule'])
            self.assertEqual(out['groups']['ttbr0_size_and_granule'][0]['line'], 1)

    def test_context_preserves_guards_and_build_marker(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            arm = root/'osfmk/arm64'
            arm.mkdir(parents=True)
            (arm/'proc_reg.h').write_text('\n'*1107+'#if EXAMPLE\n#define T0SZ_BOOT 26\n#endif\n')
            marker = root/'BUILD/obj/hakios-arch'
            marker.parent.mkdir(parents=True)
            marker.write_text('arm64e -march=armv8.3-a')
            report = context(root)
            self.assertIn('1108: #if EXAMPLE', report['contexts'][0]['text'])
            self.assertIn('1109: #define T0SZ_BOOT 26', report['contexts'][0]['text'])
            self.assertEqual(report['build_arch_marker'], 'arm64e -march=armv8.3-a')


if __name__ == '__main__':
    unittest.main()
