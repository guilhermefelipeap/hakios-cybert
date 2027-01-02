import unittest
from types import SimpleNamespace

from audit_ios27_apfs_inodes import census_inodes


class Volume:
    num_files = 2
    tree = {2: [("folder", 3, 4), ("first", 4, 8), ("second", 5, 8)],
            3: [("alias", 4, 8), ("symlink", 6, 10)]}

    def dir_entries(self, fid):
        return self.tree[fid]

    def inode(self, fid):
        return SimpleNamespace(is_reg=True, nlink=2)


class InodeTests(unittest.TestCase):
    def test_repeated_file_id(self):
        result = census_inodes(Volume())
        self.assertEqual(result["regular_file_entries"], 3)
        self.assertEqual(result["unique_regular_file_ids"], 2)
        self.assertEqual(result["extra_regular_file_references"], 1)
        self.assertTrue(result["extra_references_explain_file_count_difference"])
        self.assertEqual(result["multiply_referenced_ids_with_matching_nlink"], 1)

    def test_mismatch(self):
        volume = Volume()
        volume.num_files = 3
        volume.inode = lambda fid: SimpleNamespace(is_reg=True, nlink=1)
        result = census_inodes(volume)
        self.assertFalse(result["extra_references_explain_file_count_difference"])
        self.assertEqual(result["multiply_referenced_ids_with_different_nlink"], 1)

    def test_repeated_directory(self):
        volume = Volume()
        volume.tree = {2: [("loop", 2, 4)]}
        result = census_inodes(volume)
        self.assertEqual(result["repeated_directory_references"], 1)
        self.assertFalse(result["extra_references_explain_file_count_difference"])

    def test_limit(self):
        with self.assertRaises(ValueError):
            census_inodes(Volume(), limit=1)


if __name__ == "__main__":
    unittest.main()
