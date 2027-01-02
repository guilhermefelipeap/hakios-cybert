import unittest
import struct
from test_smmuv3_reference_qemu import assess, make_initramfs, MAP, TRANSFER, UNMAP, CONTROL, INIT

ROUTE = 'ROUTE sid=0x8 src_iova=0xfff00000 src_pa=0x41000000 dst_iova=0xfff01000 dst_pa=0x41001000'
SERIAL = '\n'.join('[    1.00] CYBERT SMMU ' + x for x in (MAP, ROUTE, TRANSFER, UNMAP, INIT))
TRACE = ('smmuv3_translate_success edu sid=0x8 iova=0xfff00000 translated=0x41000000 perm=0x1\n'
         'smmuv3_translate_success edu sid=0x8 iova=0xfff01000 translated=0x41001000 perm=0x3\n')


class ReferenceTests(unittest.TestCase):
    def test_positive(self):
        result = assess(SERIAL, TRACE, 0)
        self.assertTrue(result['translated_dma_verified'])
        self.assertFalse(result['device_mapping_verified_in_xnu'])

    def test_trace_is_required(self):
        for trace in ('', TRACE.splitlines()[0], TRACE.replace('sid=0x8', 'sid=0x9'),
                      TRACE.replace('translated=0x41001000', 'translated=0x41002000'),
                      TRACE.replace('perm=0x3', 'perm=0x1')):
            self.assertFalse(assess(SERIAL, trace, 0)['translated_dma_verified'])

    def test_failures(self):
        for serial in (SERIAL + '\nCYBERT SMMU FAIL reason=timeout', SERIAL + '\nKernel panic',
                       SERIAL.replace(UNMAP, 'UNMAP OK pages=2 invalidated=0 freed=2'),
                       SERIAL.replace('src_pa=0x41000000', 'src_pa=0xfff00000'), SERIAL + '\nCYBERT SMMU ' + MAP):
            self.assertFalse(assess(serial, TRACE, 0)['translated_dma_verified'])
        self.assertFalse(assess(SERIAL, TRACE, 'timeout')['translated_dma_verified'])

    def test_control(self):
        control = 'CYBERT SMMU ' + CONTROL + '\nCYBERT SMMU ' + INIT
        self.assertTrue(assess(control, '', 0, True)['control_rejected_before_dma'])
        self.assertFalse(assess(control, TRACE, 0, True)['control_rejected_before_dma'])
        self.assertFalse(assess(SERIAL, TRACE, 0, True)['control_rejected_before_dma'])

    def test_archive(self):
        archive = make_initramfs(b'ELF-init', b'ELF-module')
        self.assertEqual(len(archive) % 512, 0)
        self.assertEqual(archive[:6], b'070701')
        names = []
        offset = 0
        while True:
            self.assertEqual(archive[offset:offset+6], b'070701')
            fields = [int(archive[offset+6+i*8:offset+14+i*8], 16) for i in range(13)]
            name = archive[offset+110:offset+110+fields[11]-1].decode()
            names.append(name)
            offset = (offset + 110 + fields[11] + 3) & ~3
            payload = archive[offset:offset+fields[6]]
            if name == 'dev/console':
                self.assertEqual(fields[9:11], [5, 1])
            if name == 'init': self.assertEqual(payload, b'ELF-init')
            if name == 'cybert_edu_dma.ko': self.assertEqual(payload, b'ELF-module')
            offset = (offset + fields[6] + 3) & ~3
            if name == 'TRAILER!!!': break
        self.assertEqual(names, ['dev', 'dev/console', 'init', 'cybert_edu_dma.ko', 'TRAILER!!!'])


if __name__ == '__main__':
    unittest.main()
