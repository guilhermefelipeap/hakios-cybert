import struct
import tempfile
import unittest
import zipfile
from pathlib import Path

from audit_ios27_trustcache import audit, code_identities, parse_trustcache
from test_inspect_ios27_job_signature import signature_fixture


def der(tag, value):
    n = len(value)
    if n < 128:
        length = bytes([n])
    else:
        digits = n.to_bytes((n.bit_length()+7)//8, 'big')
        length = bytes([128+len(digits)])+digits
    return bytes([tag])+length+value


def cache(version, digest, htype=2, count=1, kind=b'trst'):
    record = digest + bytes([htype]) + bytes(1 if version == 1 else 3)
    payload = struct.pack('<I16sI', version, bytes(16), count)+record
    return der(0x30, der(0x16, b'IM4P')+der(0x16, kind)+der(0x16, b'1')+der(4, payload))


class TrustcacheTests(unittest.TestCase):
    def test_versions(self):
        for v, w in ((1,22),(2,24)):
            meta, entries = parse_trustcache(cache(v, bytes(20)))
            self.assertEqual(meta['record_bytes'], w)
            self.assertEqual(entries, [(bytes(20),2)])

    def test_malformed(self):
        for blob in (cache(2, bytes(20))[:-1], cache(1, bytes(20), count=2),
                     cache(2, bytes(20), kind=b'krnl'), cache(2, bytes(20))+b'X'):
            with self.assertRaises(ValueError):
                parse_trustcache(blob)

    def test_audit_only_exact_identity_and_type(self):
        content = b'original fixture content'
        identity = code_identities(signature_fixture(content), content)[0]
        digest = bytes.fromhex(identity['cdhash'])
        with tempfile.TemporaryDirectory() as tmp:
            archive = Path(tmp)/'fixture.ipsw'
            with zipfile.ZipFile(archive, 'w') as z:
                z.writestr('good.trustcache', cache(2, digest))
                z.writestr('wrong-type.trustcache', cache(1, digest, 1))
                z.writestr('wrong-hash.trustcache', cache(1, bytes(20)))
                z.writestr('bad.trustcache', b'bad')
            result = audit(archive, [identity])
        self.assertEqual(result['archives'][0]['matches'], [identity['cdhash']])
        self.assertEqual(result['archives'][1]['matches'], [])
        self.assertEqual(result['archives'][2]['matches'], [])
        self.assertIn('error', result['archives'][3])
        self.assertFalse(result['all_discovered_caches_parsed'])
        self.assertFalse(result['signature_verified'])
        self.assertFalse(result['trust_chain_verified'])


if __name__ == '__main__':
    unittest.main()
