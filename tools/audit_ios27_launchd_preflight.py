"""Combine the local launchd cache evidence without authorizing execution.

Reports whether content, exact CodeDirectory hash membership and manifest
digests agree. Never registers a service or returns a trusted-signature verdict.
"""
import argparse
import json
import zipfile
from pathlib import Path

from audit_ios27_manifest_binding import audit as manifest_audit
from audit_ios27_security import compare_files
from audit_ios27_trustcache import audit as trustcache_audit, code_identities


def correlate(copies, manifest, trust):
    checks = {
        'original_cache_artifacts_byte_identical': len(copies) == 3 and all(r['byte_identical'] for r in copies),
        'all_manifest_trustcache_digests_match': manifest['all_listed_digests_match'],
        'all_discovered_trustcaches_parsed': trust['all_discovered_caches_parsed'],
    }
    valid_cdhashes = {r['cdhash'] for r in trust['code_directories']
                      if r['page_hashes_match'] is True and r['covers_entire_file'] is True}
    checks['complete_content_hash_match'] = bool(valid_cdhashes)
    caches = {r['path']: r for r in trust['archives'] if 'error' not in r}
    bindings = []
    for identity in manifest['identities']:
        static = [r for r in identity['trustcaches'] if r['component'] == 'StaticTrustCache']
        checked = len(static) == 1
        if checked:
            row = static[0]
            cache = caches.get(row['archive_member'], {})
            checked = (row['digest_matches'] is True and cache.get('image4_type') == 'trst'
                       and bool(valid_cdhashes.intersection(cache.get('matches', []))))
        bindings.append({'device_class': identity['device_class'], 'variant': identity['variant'],
                         'static_cache_content_binding_matches': checked})
    checks['static_cache_binding_for_every_identity'] = bool(bindings) and all(
        r['static_cache_content_binding_matches'] for r in bindings)
    return {'checks': checks, 'identity_bindings': bindings,
            'local_consistency_passed': all(checks.values()),
            'apple_signature_verified': False, 'trust_chain_verified': False,
            'execution_authorized_by_audit': False,
            'status': 'blocked_missing_authenticated_trust_chain',
            'scope': 'Read-only consistency audit, not an AMFI implementation or authorization decision'}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('ipsw', type=Path)
    ap.add_argument('rootfs', type=Path)
    ap.add_argument('staged_tree', type=Path)
    args = ap.parse_args()
    root, staged = args.rootfs.resolve(strict=True), args.staged_tree.resolve(strict=True)
    copies = compare_files(root, staged)
    if not all(r['source_present'] for r in copies):
        ap.error('Required original artifacts absent or not confined to rootfs')
    sig = root/'System/Library/xpc/launchd.plist.sig'
    content = root/'System/Library/xpc/launchd.plist'
    if any(p.stat().st_size > 32*1024*1024 for p in (sig, content)):
        ap.error('Original artifact exceeds size bound')
    with zipfile.ZipFile(args.ipsw) as archive:
        manifest = manifest_audit(archive)
    trust = trustcache_audit(args.ipsw, code_identities(sig.read_bytes(), content.read_bytes()))
    result = correlate(copies, manifest, trust)
    print(json.dumps(result, indent=2))
    if not result['local_consistency_passed']:
        raise SystemExit(2)


if __name__ == '__main__':
    main()
