from pathlib import Path
import struct
import tempfile
import unittest

from audit_ios27_cache_addresses import audit, mappings, MAP, crash_records, instruction_window


class CacheAddressTests(unittest.TestCase):
    def test_mapping_and_slide(self):
        with tempfile.TemporaryDirectory() as d:
            directory = Path(d)
            path = directory / 'dyld_shared_cache_arm64e.1'
            header = b'dyld_v1  arm64e'.ljust(16, b'\0') + struct.pack('<II', 24, 1)
            raw = header + MAP.pack(0x180000000, 0x1000, 0, 5, 5)
            path.write_bytes(raw.ljust(0x1000, b'\0'))
            result = audit(directory, [0x180000004, 0x180001000])
            self.assertEqual(result['cache_files_parsed'], 1)
            self.assertEqual(len(result['matches']), 1)
            self.assertEqual(result['matches'][0]['file_offset'], '0x4')
            self.assertTrue(result['matches'][0]['executable'])
            self.assertFalse(result['runtime_mapping_verified'])
            hit = audit(directory, [0x180004004], 0x4000)['matches'][0]
            self.assertEqual(hit['file_offset'], '0x4')
            window = instruction_window(directory, hit, 0x4000, before=12, after=1)
            self.assertEqual(len(window['words']), 3)
            self.assertEqual(window['words'][1]['runtime_address'], '0x180004004')
            self.assertTrue(window['words'][1]['selected'])

    def test_direct_call_target(self):
        with tempfile.TemporaryDirectory() as d:
            directory = Path(d)
            path = directory / 'dyld_shared_cache_arm64e'
            data = bytearray(0x1000)
            data[:24] = b'dyld_v1'.ljust(16,b'\0')+struct.pack('<II',24,1)
            data[24:24+MAP.size] = MAP.pack(0x180000000,0x1000,0,5,5)
            struct.pack_into('<I', data, 0x100, 0x97fffffc)  # BL -16
            path.write_bytes(data)
            hit = audit(directory,[0x180004100],0x4000)['matches'][0]
            window = instruction_window(directory,hit,0x4000,before=0,after=0)
            self.assertEqual(window['direct_call_target'], '0x1800040f0')

    def test_crash_rows_deduplicated_with_exact_slide(self):
        line = 'hakios: crash df[4] signal 11 pc 18e6bf170 lr 18e6bf4a4 sp 16f22b1a0 far 601fc070c30 esr 92000004 slide e2a4000'
        records = crash_records([line, '[ 11.00]: '+line, 'unrelated'])
        self.assertEqual(len(records), 1)
        self.assertEqual(records[0]['process'], 'df')
        self.assertEqual(int(records[0]['pc'], 16)-int(records[0]['slide'], 16), 0x18041b170)

    def test_reject_bad_table(self):
        with tempfile.TemporaryDirectory() as d:
            path = Path(d) / 'dyld_shared_cache_arm64e'
            path.write_bytes(b'dyld_v1'.ljust(16, b'\0') + struct.pack('<II', 24, 1))
            with self.assertRaises(ValueError):
                mappings(path)


if __name__ == '__main__':
    unittest.main()
