import unittest

from audit_ios27_launchd_preflight import correlate


def fixtures():
    copies = [{'byte_identical': True} for _ in range(3)]
    manifest = {'all_listed_digests_match': True, 'identities': [
        {'device_class': 'fixture', 'variant': 'fixture', 'trustcaches': [
            {'component': 'StaticTrustCache', 'archive_member': 'Firmware/static.trustcache', 'digest_matches': True}]}]}
    trust = {'all_discovered_caches_parsed': True, 'code_directories': [
        {'cdhash': 'fixture', 'page_hashes_match': True, 'covers_entire_file': True}],
        'archives': [{'path': 'Firmware/static.trustcache', 'image4_type': 'trst', 'matches': ['fixture']}]}
    return copies, manifest, trust


class LaunchdPreflightTests(unittest.TestCase):
    def test_local_pass_does_not_authorize(self):
        result = correlate(*fixtures())
        self.assertTrue(result['local_consistency_passed'])
        self.assertFalse(result['execution_authorized_by_audit'])
        self.assertFalse(result['trust_chain_verified'])

    def test_wrong_cache_type(self):
        copies, manifest, trust = fixtures()
        trust['archives'][0]['image4_type'] = 'rtsc'
        self.assertFalse(correlate(copies, manifest, trust)['local_consistency_passed'])

    def test_unmatched_content(self):
        copies, manifest, trust = fixtures()
        trust['code_directories'][0]['page_hashes_match'] = False
        self.assertFalse(correlate(copies, manifest, trust)['local_consistency_passed'])

    def test_modified_staged_file(self):
        copies, manifest, trust = fixtures()
        copies[0]['byte_identical'] = False
        self.assertFalse(correlate(copies, manifest, trust)['local_consistency_passed'])


if __name__ == '__main__':
    unittest.main()
