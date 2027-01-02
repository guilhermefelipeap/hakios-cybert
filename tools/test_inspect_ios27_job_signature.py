"""Structural tests with synthetic CodeDirectory and content fixtures."""
import hashlib
import struct
import unittest
from inspect_ios27_job_signature import inspect_signature, parse_superblob


def signature_fixture(content):
    ident = b'fixture\0'
    offset = 44+len(ident)
    hashes = b''.join(hashlib.sha256(content[i:i+16]).digest() for i in range(0,len(content),16))
    cd = (struct.pack('>9I',0xFADE0C02,offset+len(hashes),0x20001,0,offset,44,0,len(hashes)//32,len(content))+
          struct.pack('>4B',32,2,0,4)+bytes(4)+ident+hashes)
    return struct.pack('>5I',0xFADE0CC0,20+len(cd),1,0,20)+cd


class SignatureTests(unittest.TestCase):
    def test_hashes_match_without_signature_trust(self):
        content = b'original fixture content'
        result = inspect_signature(signature_fixture(content),content)
        cd = result['entries'][0]['code_directory']
        self.assertTrue(cd['page_hashes_match'])
        self.assertTrue(cd['covers_entire_file'])
        self.assertEqual(cd['matching_pages'],2)
        self.assertFalse(result['signature_verified'])
        self.assertFalse(result['trust_chain_verified'])

    def test_changed_content_detected(self):
        content = b'original fixture content'
        result = inspect_signature(signature_fixture(content),b'X'+content[1:])
        self.assertFalse(result['entries'][0]['code_directory']['page_hashes_match'])

    def test_coverage_not_assumed_for_extra_content(self):
        content = b'original fixture content'
        result = inspect_signature(signature_fixture(content),content+b'extra')
        self.assertFalse(result['entries'][0]['code_directory']['covers_entire_file'])

    def test_truncated_or_invalid_offset(self):
        blob = signature_fixture(b'fixture')
        with self.assertRaises(ValueError):
            parse_superblob(blob[:-1])
        changed = bytearray(blob)
        struct.pack_into('>I',changed,16,4)
        with self.assertRaises(ValueError):
            parse_superblob(changed)


if __name__ == '__main__':
    unittest.main()
