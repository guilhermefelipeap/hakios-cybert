import hashlib
import io
import plistlib
import unittest
import zipfile

from audit_ios27_manifest_binding import audit


def fixture(expected, contents):
    stream = io.BytesIO()
    path = 'Firmware/test.trustcache'
    manifest = {'ProductVersion': '27.2', 'ProductBuildVersion': 'fixture', 'BuildIdentities': [
        {'Info': {'DeviceClass': 'fixture'}, 'Manifest': {'StaticTrustCache': {
            'Info': {'Path': path}, 'Digest': expected, 'Trusted': True}}}]}
    with zipfile.ZipFile(stream, 'w') as archive:
        archive.writestr('BuildManifest.plist', plistlib.dumps(manifest))
        archive.writestr(path, contents)
    return zipfile.ZipFile(stream)


class ManifestBindingTests(unittest.TestCase):
    def test_match_never_authorizes(self):
        with fixture(hashlib.sha384(b'abc').digest(), b'abc') as archive:
            result = audit(archive)
        self.assertTrue(result['all_listed_digests_match'])
        self.assertFalse(result['trust_chain_verified'])
        self.assertFalse(result['manifest_signature_verified'])

    def test_mismatch(self):
        with fixture(hashlib.sha384(b'abc').digest(), b'wrong') as archive:
            self.assertFalse(audit(archive)['all_listed_digests_match'])

    def test_invalid_digest(self):
        with fixture(b'bad', b'abc') as archive, self.assertRaises(ValueError):
            audit(archive)


if __name__ == '__main__':
    unittest.main()
