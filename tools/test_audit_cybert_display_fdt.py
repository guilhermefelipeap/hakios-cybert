import struct
import unittest

from audit_cybert_display_fdt import audit, gic_spis


def fixture(irq_width=3):
    s, d = bytearray(), bytearray()
    def u(*v): return struct.pack('>'+'I'*len(v), *v)
    def aligned(v): return v + bytes(-len(v) % 4)
    def begin(name): d.extend(u(1) + aligned(name.encode()+b'\0'))
    def prop(name, value):
        offset = len(s)
        s.extend(name.encode()+b'\0')
        d.extend(u(3, len(value), offset) + aligned(value))
    def end(): d.extend(u(2))
    begin('')
    prop('#address-cells', u(2)); prop('#size-cells', u(2))
    prop('interrupt-parent', u(42))
    begin('chosen'); prop('bootargs', b'PRIVATE_DO_NOT_PRINT\0'); end()
    begin('gic@c000000'); prop('compatible', b'arm,gic-v3\0'); prop('phandle', u(42)); prop('#interrupt-cells', u(irq_width)); end()
    begin('soc'); prop('#address-cells', u(2)); prop('#size-cells', u(2)); prop('ranges', b'')
    begin('disp-ovl0@14402000'); prop('compatible', b'mediatek,mt6897-disp-ovl\0')
    prop('reg', u(0,0x14402000,0,0x1000)); prop('interrupts', u(0,387,4,*([0] if irq_width==4 else []))); prop('iommus', u(17,1)); end()
    begin('disp1-ovl0@14602000'); prop('status', b'disabled\0'); prop('interrupts', u(0,431,4,*([0] if irq_width==4 else []))); end()
    begin('provider@1e802000'); prop('compatible', b'mediatek,mt6897-disp-iommu\0'); prop('phandle', u(17)); prop('#iommu-cells', u(1)); end()
    end(); end(); d.extend(u(9))
    return u(0xd00dfeed,56+len(d)+len(s),56,56+len(d),40,17,16,0,len(s),len(d))+bytes(16)+d+s


class DisplayFDTTests(unittest.TestCase):
    def test_topology(self):
        result = audit(fixture())
        self.assertEqual(len(result['nodes']), 3)
        a, b, _ = result['nodes']
        self.assertEqual(a['gic_spi_numbers'], [387])
        self.assertEqual(a['reg_cells'], ['0x0','0x14402000','0x0','0x1000'])
        self.assertEqual(a['parent_ranges'], 'identity')
        self.assertTrue(a['dt_enabled'])
        self.assertFalse(b['dt_enabled'])
        self.assertFalse(result['actual_scanout_verified'])
        self.assertNotIn('PRIVATE_DO_NOT_PRINT', repr(result))
        self.assertEqual(a['iommu_refs'], [{'provider':'/soc/provider@1e802000', 'compatible':['mediatek,mt6897-disp-iommu'], 'args':[1]}])

    def test_gic_four_cell(self):
        a, b, _ = audit(fixture(4), focus=True)['nodes']
        self.assertEqual(a['interrupt_parent_cells'], [4])
        self.assertEqual(a['gic_spi_numbers'], [387])
        self.assertEqual(b['gic_spi_numbers'], [431])
        self.assertEqual(gic_spis([0,387,4,1], ['arm,gic-v3'], [4]), [])
        self.assertEqual(gic_spis([0,387,4], ['arm,gic-v3'], [4]), [])

    def test_truncated(self):
        with self.assertRaises(ValueError): audit(fixture()[:-1])


if __name__ == '__main__':
    unittest.main()
