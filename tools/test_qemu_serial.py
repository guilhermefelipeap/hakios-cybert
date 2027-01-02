"""Regression checks for the diagnostic console, independent of the VM."""
import unittest
from teste_qemu import assess
from qemu_input import validate_input

PS = "  PID  PPID  UID  NAME\n    1     0    0  launchd\n"
LOG = f"""phys window f4000000 size cc000000, claim status 0
Darwin Kernel Version 12377.121.6:
compressor : 0x100000000 - 0x1cbf00000 (3263M)
BSD root: md0
apfs: volume 0 "Root"
user space: /sbin/launchd, pid 1
  processors 8
  memory 3263 MB
a shell on the console
# sysctl hw.ncpu hw.activecpu hw.memsize
ps
mmap /sbin/launchd
fork
shm
ps
hw.activecpu: 8
hw.ncpu: 8
hw.memsize: 3421503488
hw.pagesize: 16384
kern.osrelease: 12377.121.6
# {PS}# mmap: /sbin/launchd, 155336 bytes: its pages and its reads agree
# fork: child 2 saw 2 in its copy, the parent still 1
# shm: 16 KB shared with a child, its writes seen at both ends
# {PS}"""


class SerialTests(unittest.TestCase):
    def check_log(self, log):
        return assess(log, 8, False, True, userspace=True)

    def test_early_echo(self):
        self.assertEqual(self.check_log(LOG), [])

    def test_missing_second_ps(self):
        self.assertIn("ps final", self.check_log(LOG.removesuffix(PS)))

    def test_out_of_order(self):
        self.assertIn("ps final", self.check_log(LOG.removesuffix(PS).replace(PS, PS * 2)))

    def test_interleaved_serial(self):
        self.assertIn("hw.ncpu", self.check_log(LOG.replace("hw.ncpu: 8", "hw.ncpu: ps\n8")))


class InputTests(unittest.TestCase):
    transcript = """draw: a picture of 1125 x 2436 on the screen: surface 1, swap 1
input: waiting for 5 records
touch down finger 0 at 16384,49152
touch move finger 0 at 49152,16384
touch up finger 0 at 49152,16384
button down home
button up home
draw: a picture of 1125 x 2436 on the screen: surface 2, swap 2
"""

    def test_complete(self):
        self.assertEqual(len(validate_input(self.transcript)), 5)

    def test_wrong_axis(self):
        with self.assertRaises(ValueError):
            validate_input(self.transcript.replace("16384,49152", "49152,16384"))

    def test_missed_release(self):
        with self.assertRaises(ValueError):
            validate_input(self.transcript.replace("button up home", ""))

    def test_replayed_frame(self):
        with self.assertRaises(ValueError):
            validate_input(self.transcript.replace("surface 2, swap 2", "surface 1, swap 1"))


if __name__ == "__main__":
    unittest.main()
