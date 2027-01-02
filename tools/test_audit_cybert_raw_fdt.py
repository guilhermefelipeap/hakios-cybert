import struct
import unittest

from audit_cybert_raw_fdt import audit


def fixture(header_reservations=(), dynamic=True):
    strings = bytearray()
    data = bytearray()

    def u32(*values):
        return struct.pack('>'+'I'*len(values), *values)

    def padded(raw):
        return raw + b'\0' * (-len(raw) % 4)

    def begin(name):
        data.extend(u32(1) + padded(name.encode()+b'\0'))

    def prop(name, value):
        pos = len(strings)
        strings.extend(name.encode()+b'\0')
        data.extend(u32(3, len(value), pos) + padded(value))

    def end():
        data.extend(u32(2))

    begin('')
    prop('#address-cells', u32(2))
    prop('#size-cells', u32(2))
    begin('chosen')
    prop('bootargs', b'PRIVATE_TEST_VALUE\0')
    end()
    begin('memory@40000000')
    prop('reg', u32(0, 0x40000000, 3, 0))
    end()
    begin('reserved-memory')
    prop('#address-cells', u32(2))
    prop('#size-cells', u32(2))
    prop('ranges', b'')
    begin('fixed@52001000')
    prop('reg', u32(0, 0x52001000, 0, 4096))
    end()
    if dynamic:
        begin('dynamic')
        prop('size', u32(0, 4096))
        prop('alignment', u32(0, 4096))
        prop('alloc-ranges', u32(0, 0x60000000, 0, 0x10000))
        prop('no-map', b'')
        end()
    end()
    end()
    data.extend(u32(9))
    rsv = b''.join(struct.pack('>QQ', a,n) for a,n in header_reservations) + bytes(16)
    so = 40 + len(rsv)
    st = so + len(data)
    total = st + len(strings)
    return u32(0xd00dfeed,total,so,st,40,17,16,0,len(strings),len(data)) + rsv + data + strings


class RawFDTTests(unittest.TestCase):
    def test_memory_only(self):
        result = audit(fixture())
        self.assertEqual(result['fixed_reservation_count'], 1)
        self.assertEqual(result['header_reservation_count'], 0)
        self.assertTrue(result['unresolved_reservations'])
        request = result['dynamic_reservation_requests'][0]
        self.assertEqual(request['alignment_bytes'], 4096)
        self.assertTrue(request['no_map'])
        self.assertFalse(request['resolved_physical_address'])
        self.assertFalse(result['device_installation_ready'])
        self.assertEqual(result['loader_window_comparison']['phone_efi_pool']['fixed_reservation_overlap_count'], 1)
        self.assertNotIn('PRIVATE_TEST_VALUE', repr(result))

    def test_header_overlap(self):
        result = audit(fixture([(0x50000000, 4096)], dynamic=False))
        self.assertEqual(result['combined_reservation_records'], 2)
        self.assertEqual(result['loader_window_comparison']['efi_pe']['header_reservation_overlap_count'], 1)
        self.assertFalse(result['physical_ram_window_verified'])

    def test_invalid_header(self):
        with self.assertRaises(ValueError):
            audit(fixture()[:-1])

    def test_missing_reservation_terminator(self):
        blob = bytearray(fixture())
        struct.pack_into('>QQ', blob, 40, 0x40000000, 4096)
        with self.assertRaises(ValueError):
            audit(blob)

    def test_capacity(self):
        result = audit(fixture([(0x40000000+4096*i, 4096) for i in range(64)]))
        self.assertTrue(result['exceeds_current_parser_limit'])


if __name__ == '__main__':
    unittest.main()
