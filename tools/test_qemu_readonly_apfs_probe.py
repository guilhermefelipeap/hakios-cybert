import unittest

from qemu_readonly_apfs_probe import GUEST_FILE, EXTRA_FILES, HASH_RESULT, MOUNT_OK, PROMPT, fnv1a, hash_matches, sample_results, runtime_plan


class ProbeTests(unittest.TestCase):
    def test_fnv(self):
        self.assertEqual(fnv1a(b""), "cbf29ce484222325")
        self.assertEqual(fnv1a(b"hello"), "a430d84680aabd0b")

    def test_mount_echo_is_not_success(self):
        self.assertIsNone(MOUNT_OK.search(b"# mount apfs /dev/rvblk0 /mnt\r\n"))
        self.assertIsNone(MOUNT_OK.search(b"mount: not mounted, 22\n"))
        self.assertIsNotNone(MOUNT_OK.search(b"\r\n/dev/rvblk0 on /mnt\r\n"))

    def test_prompt(self):
        self.assertIsNotNone(PROMPT.search(b"\r\n# memory:"))
        self.assertIsNone(PROMPT.search(b"not a # prompt"))

    def test_file_hash(self):
        expected = b"hello"
        line = f"\r\n{GUEST_FILE}: 5 bytes in 8 ms, fnv1a {fnv1a(expected)}\r\n".encode()
        self.assertTrue(hash_matches(line, expected))
        self.assertFalse(hash_matches(line, b"other"))
        self.assertFalse(hash_matches(line.replace(b"5 bytes", b"4 bytes"), expected))
        self.assertIsNone(HASH_RESULT.search(f"# hash {GUEST_FILE}\r\n".encode()))

    def test_multiple_samples(self):
        samples = {GUEST_FILE: b"hello", EXTRA_FILES[0]: b"abc", EXTRA_FILES[1]: b"def"}
        def line(path, data):
            return f"{path}: {len(data)} bytes in 1 ms, fnv1a {fnv1a(data)}\n".encode()
        complete = b"".join(line(path, data) for path, data in samples.items())
        self.assertTrue(all(item["matches"] for item in sample_results(complete, samples).values()))
        missing = line(GUEST_FILE, b"hello") + line(EXTRA_FILES[0], b"bad")
        result = sample_results(missing, samples)
        self.assertTrue(result[GUEST_FILE]["matches"])
        self.assertFalse(result[EXTRA_FILES[0]]["matches"])
        self.assertFalse(result[EXTRA_FILES[1]]["matches"])
        self.assertIsNone(result[EXTRA_FILES[1]]["guest_bytes"])

    def test_runtime_fixed_commands_and_evidence(self):
        samples = {EXTRA_FILES[0]: b"abc", EXTRA_FILES[1]: b"defg"}
        plan = runtime_plan(samples)
        self.assertEqual([name for name, _ in plan], [
            "mmap /mnt/sbin/launchd", "mmap /mnt/usr/lib/dyld", "mach 128", "threads 8"])
        cases = [
            b"\r\nmmap: /mnt/sbin/launchd, 3 bytes: its pages and its reads agree\r\n",
            b"\r\nmmap: /mnt/usr/lib/dyld, 4 bytes: its pages and its reads agree\r\n",
            b"\nmach: 128 messages to itself through a port, 345 ns each\n",
            b"\nthreads: 8 threads on 8 processors did in 55 ms what one does in 100 ms\n",
        ]
        for (name, pattern), line in zip(plan, cases):
            self.assertIsNotNone(pattern.search(line))
            self.assertIsNone(pattern.search(("# " + name + "\n").encode()))
        self.assertIsNone(plan[0][1].search(cases[0].replace(b"agree", b"DIFFER")))
        self.assertIsNone(plan[3][1].search(cases[3].replace(b"8 processors", b"1 processor")))
        with self.assertRaises(ValueError):
            runtime_plan({})


if __name__ == "__main__":
    unittest.main()
