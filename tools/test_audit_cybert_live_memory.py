import struct
import unittest
from audit_cybert_live_memory import parse_report


def fixture():
    def row(k, data=b''):
        return k+'|'+data.hex()
    return '\n'.join([row(k,struct.pack('>I',2)) for k in ('root_addr','root_size','reserved_addr','reserved_size')]
        +[row('reserved_ranges'),row('memory/memory',struct.pack('>QQ',0x40000000,0x300000000)),
          row('node/fixed'),row('reg/fixed',struct.pack('>QQ',0x70000000,0x1000)),
          row('node/dynamic'),row('size/dynamic',struct.pack('>Q',0x2000))])


class LiveMemoryTests(unittest.TestCase):
    def test_pool_overlap(self):
        report=parse_report(fixture())
        self.assertEqual(report['fixed_reservation_count'],1)
        self.assertEqual(report['loader_window_comparison']['phone_efi_pool']['overlapping_nodes'],['fixed'])
        self.assertEqual(report['dynamic_reservation_nodes'],['dynamic'])
        self.assertEqual(report['dynamic_requested_bytes_total'],0x2000)
        self.assertFalse(report['physical_ram_window_verified'])

    def test_dynamic_constraints_not_resolution(self):
        text=fixture()+'\nalignment/dynamic|'+struct.pack('>Q',0x1000).hex()
        text+='\nalloc-ranges/dynamic|'+struct.pack('>QQ',0x60000000,0x10000).hex()
        text+='\nno-map/dynamic|'
        req=parse_report(text)['dynamic_reservation_requests'][0]
        self.assertEqual(req['requested_bytes'],0x2000)
        self.assertEqual(req['alignment_bytes'],0x1000)
        self.assertEqual(req['allocation_constraints'],[{'base':'0x60000000','size_bytes':0x10000}])
        self.assertTrue(req['no_map'])
        self.assertFalse(req['resolved_physical_address'])

    def test_malformed_dynamic_size(self):
        with self.assertRaises(ValueError):
            parse_report(fixture().replace('size/dynamic|0000000000002000','size/dynamic|00'))

    def test_missing_cells(self):
        with self.assertRaises(ValueError):
            parse_report('memory/memory|00')

    def test_duplicate(self):
        with self.assertRaises(ValueError):
            parse_report(fixture()+'\nnode/fixed|')


if __name__=='__main__':
    unittest.main()
