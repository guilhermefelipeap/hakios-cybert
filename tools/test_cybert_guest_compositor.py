import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import cybert_guest_compositor as guest


class GuestCompositorTests(unittest.TestCase):
    def test_capture(self):
        header = b"P6\n916 2034\n255\n"
        for b in (False, True):
            background = bytes.fromhex("00c800" if b else "0000c8")
            pixels = bytearray(background * (916 * 2034))
            center = 3 * (1000 * 916 + 440)
            pixels[center:center + 3] = bytes.fromhex("646400" if b else "640064")
            data = header + pixels
            self.assertTrue(guest.validate_capture(data, b))
            self.assertFalse(guest.validate_capture(data, not b))
            self.assertFalse(guest.validate_capture(data[:-1], b))
            self.assertFalse(guest.validate_capture(header + background * (916 * 2034), b))

    def test_build_isolated(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            upstream = root / "upstream"
            boot = upstream / "arch/arm64/boot"
            boot.mkdir(parents=True)
            original = upstream / "tools/qemu-init/iokit.c"
            original.parent.mkdir(parents=True)
            source = "void\ncommand_draw(int argc, char **argv)\n{\npaint((uint32_t *)base, width, height, row_bytes);\n/* FB_SWAP_END */\n}\n"
            original.write_text(source)
            for name in ("tools/qemu-root.sh", "kernel/host/llvm/place-kernel.py", "tools/apfs/mkapfs.py"):
                path = upstream / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("")
            work = root / "work"
            work.mkdir()
            with patch.object(guest.shutil, "which", return_value="/usr/bin/clang"), patch.object(guest.subprocess, "run") as run:
                self.assertEqual(guest.build(work, boot, {"PATH": "/usr/bin"}), work / "compositor.apfs")
                run.assert_called_once()
            staged = work / "compositor-diagnostic/tools/qemu-init"
            self.assertEqual(original.read_text(), source)
            self.assertIn('guest_composite((uint8_t *)base', (staged / "iokit.c").read_text())
            self.assertTrue((staged / "cybert_cpu_compositor.c").is_file())
            self.assertTrue((staged / "guest_compositor.h").is_file())


if __name__ == "__main__":
    unittest.main()
