import tempfile
import unittest
from pathlib import Path

from audit_ios27_dyld_pager import locate


class PagerAuditTests(unittest.TestCase):
    def test_inline_header_definition_and_sptm_order(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            arm = root / 'osfmk/arm64'
            (arm / 'sptm').mkdir(parents=True)
            (arm / 'sptm/pmap.c').write_text('void *\npmap_sign_user_ptr(void *p)\n{\nreturn p;\n}\n')
            (arm / 'pmap.h').write_text('void *pmap_sign_user_ptr(void *p);\n'
                                     'static inline void * pmap_sign_user_ptr(void *p)\n{\nreturn p;\n}\n')
            (arm / 'caller.c').write_text('void test(void) {\n    pmap_sign_user_ptr(0);\n}\n')
            hits = locate(root, 'pmap_sign_user_ptr', ('osfmk/arm64',))
            self.assertEqual(len(hits), 2)
            self.assertEqual(hits[0]['definition_line'], 2)
            self.assertFalse(hits[0]['sptm_path'])
            self.assertTrue(hits[1]['sptm_path'])


if __name__ == '__main__':
    unittest.main()
