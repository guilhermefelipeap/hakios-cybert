#!/usr/bin/env python3
"""
Unit tests for Phase 3C.2A PCI/ECAM + SMMUv3 read-only serial marker parser
and isolated staging helper (prepare_xnu_pci_smmu_probe.py).
"""
import tempfile
import unittest
from pathlib import Path

import prepare_xnu_pci_smmu_probe as mod


GOOD_SERIAL = """
CYBERT SMP READY: 8/8 (RRRRRRRR)
CYBERT PCI EDU OK bdf=00:01.0 sid=0x8 vid=0x1234 did=0x11e8 cmd=0x2 bme=0 bar0=0x00000000
CYBERT SMMUV3 CAPS OK base=0x9050000 idr0=0x180f3af idr1=0x6000002 idr5=0x15 smmuen=0 s1p=1 gran4k=1 dma=0 writes=0
"""

NEG_SERIAL = """
CYBERT SMP READY: 8/8 (RRRRRRRR)
CYBERT PCI EDU OK bdf=00:01.0 sid=0x8 vid=0x1234 did=0x11e8 cmd=0x2 bme=0 bar0=0x00000000
CYBERT SMMUV3 CONTROL REJECTED reason=no-smmuv3-node dma=0 writes=0
"""


class TestPciSmmuProbe(unittest.TestCase):
    def test_parse_positive_markers(self):
        r = mod.parse_serial(GOOD_SERIAL, expect_smmu=True)
        self.assertTrue(r["edu_found"])
        self.assertEqual(r["sid"], "0x8")
        self.assertEqual(r["bme"], 0)
        self.assertTrue(r["smmu_caps_ok"])
        self.assertEqual(r["smmuen"], 0)
        self.assertEqual(r["writes"], 0)
        self.assertEqual(r["dma"], 0)
        self.assertTrue(r["phase_3c2a_passed"])

    def test_reject_active_bme(self):
        bad = GOOD_SERIAL.replace("bme=0", "bme=1")
        r = mod.parse_serial(bad, expect_smmu=True)
        self.assertFalse(r["phase_3c2a_passed"])

    def test_reject_unexpected_device(self):
        bad = GOOD_SERIAL.replace("vid=0x1234 did=0x11e8", "vid=0x8086 did=0x100e")
        r = mod.parse_serial(bad, expect_smmu=True)
        self.assertFalse(r["phase_3c2a_passed"])

    def test_parse_negative_control_iommu_none(self):
        r = mod.parse_serial(NEG_SERIAL, expect_smmu=False)
        self.assertTrue(r["edu_found"])
        self.assertTrue(r["control_rejected"])
        self.assertTrue(r["phase_3c2a_negative_passed"])

    def test_negative_control_fails_if_smmu_claimed(self):
        r = mod.parse_serial(GOOD_SERIAL, expect_smmu=False)
        self.assertFalse(r["phase_3c2a_negative_passed"])

    def test_stage_into_mock_tree(self):
        with tempfile.TemporaryDirectory() as td:
            fb = Path(td) / "iokit/Kernel/MiniIOMobileFramebuffer.cpp"
            fb.parent.mkdir(parents=True)
            fb.write_text('static void probe_end(void) {}\n'
                          '/* cybert_dma_alloc_probe_done */\n'
                          'void init_fb(void) {\n'
                          '    cybert_dma_alloc_probe();\n'
                          '}\n')
            inc = Path(td) / "dummy.inc"
            inc.write_text("// ok\n")
            res = mod.stage_tree(Path(td), marker_check=False)
            self.assertEqual(res["target"], "iokit/Kernel/MiniIOMobileFramebuffer.cpp")
            self.assertIn("cybert_pci_smmu_probe()", fb.read_text())


if __name__ == "__main__":
    unittest.main()
