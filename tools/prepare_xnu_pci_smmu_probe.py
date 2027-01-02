#!/usr/bin/env python3
"""
Stage the Phase 3C.2A read-only PCI/ECAM + SMMUv3 probe into an isolated
copy of the open XNU tree, and parse/verify serial markers.

Never modifies upstream repositories or physical hardware.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import re
import shutil
import sys
from pathlib import Path

EDU_RE = re.compile(
    r"CYBERT PCI EDU OK bdf=(?P<bdf>[0-9a-f:.\-]+) sid=(?P<sid>0x[0-9a-f]+) "
    r"vid=(?P<vid>0x[0-9a-f]+) did=(?P<did>0x[0-9a-f]+) cmd=(?P<cmd>0x[0-9a-f]+) "
    r"bme=(?P<bme>\d+) bar0=(?P<bar0>0x[0-9a-f]+)"
)
SMMU_RE = re.compile(
    r"CYBERT SMMUV3 CAPS OK base=(?P<base>0x[0-9a-f]+) idr0=(?P<idr0>0x[0-9a-f]+) "
    r"idr1=(?P<idr1>0x[0-9a-f]+) idr5=(?P<idr5>0x[0-9a-f]+) "
    r"smmuen=(?P<smmuen>\d+) s1p=(?P<s1p>\d+) gran4k=(?P<gran4k>\d+) "
    r"dma=(?P<dma>\d+) writes=(?P<writes>\d+)"
)
NEG_RE = re.compile(
    r"CYBERT SMMUV3 CONTROL REJECTED reason=(?P<reason>[a-z0-9\-]+) dma=(?P<dma>\d+) writes=(?P<writes>\d+)"
)


def sha256_file(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def stage_tree(xnu_copy: Path, marker_check: bool = True) -> dict:
    repo = Path(__file__).resolve().parents[1]
    fb = xnu_copy / "iokit/Kernel/MiniIOMobileFramebuffer.cpp"
    if not fb.is_file():
        raise SystemExit(f"Missing target in isolated copy: {fb}")

    before = sha256_file(fb)
    code = fb.read_text()

    if "cybert_pci_smmu_probe" in code:
        return {"target": "iokit/Kernel/MiniIOMobileFramebuffer.cpp", "already_staged": True, "before_sha256": before}

    hdr_src = repo / "kernel/cybert/cybert_pci_smmu_probe.h"
    inc_src = repo / "kernel/cybert/cybert_xnu_pci_smmu_probe.inc"
    if marker_check:
        shutil.copyfile(hdr_src, fb.parent / "cybert_pci_smmu_probe.h")
        inc_code = inc_src.read_text()
    else:
        inc_code = "static void cybert_pci_smmu_probe(void) {}\n"

    call_anchor = "cybert_dma_alloc_probe();"
    if code.count(call_anchor) != 1:
        raise SystemExit(f"Expected exactly 1 '{call_anchor}' anchor in {fb}")

    # Inject helper definition immediately before the first line containing call_anchor's enclosing function?
    # Safest: inject right before `cybert_dma_alloc_probe();`'s caller line after inserting helper at top of probe block.
    marker_comment = "/* cybert_dma_alloc_probe_done */"
    if marker_comment in code:
        code = code.replace(marker_comment, marker_comment + "\n" + inc_code, 1)
    else:
        # Place before `static void\ncybert_dma_alloc_probe` or right before `void` caller.
        fn_anchor = "static void cybert_dma_alloc_probe(void)"
        if fn_anchor in code:
            code = code.replace(fn_anchor, inc_code + "\n" + fn_anchor, 1)
        else:
            fn_anchor2 = "cybert_dma_alloc_probe(void)"
            idx = code.find(fn_anchor2)
            if idx < 0:
                raise SystemExit("Could not find helper insertion anchor in MiniIOMobileFramebuffer.cpp")
            line_start = code.rfind("\n", 0, idx)
            # Go back one line if `static void` is on previous line
            prev_start = code.rfind("\n", 0, max(0, line_start))
            if "static" in code[prev_start:line_start]:
                line_start = prev_start
            code = code[:line_start] + "\n" + inc_code + "\n" + code[line_start:]

    code = code.replace(call_anchor, call_anchor + "\n    cybert_pci_smmu_probe();", 1)
    fb.write_text(code)
    after = sha256_file(fb)
    return {
        "target": "iokit/Kernel/MiniIOMobileFramebuffer.cpp",
        "before_sha256": before,
        "after_sha256": after,
        "scope": "Phase 3C.2A read-only PCI/ECAM + SMMUv3 probe; QEMU-only, zero writes, zero DMA",
    }


def parse_serial(text: str, expect_smmu: bool) -> dict:
    edu_m = EDU_RE.search(text)
    smmu_m = SMMU_RE.search(text)
    neg_m = NEG_RE.search(text)

    res = {
        "edu_found": False,
        "bdf": None,
        "sid": None,
        "vid": None,
        "did": None,
        "cmd": None,
        "bme": None,
        "bar0": None,
        "smmu_caps_ok": False,
        "smmu_base": None,
        "idr0": None,
        "idr1": None,
        "idr5": None,
        "smmuen": None,
        "s1p": None,
        "gran4k": None,
        "dma": None,
        "writes": None,
        "control_rejected": False,
        "control_reason": None,
        "phase_3c2a_passed": False,
        "phase_3c2a_negative_passed": False,
    }

    if edu_m:
        g = edu_m.groupdict()
        res.update(
            edu_found=(g["vid"] == "0x1234" and g["did"] == "0x11e8"),
            bdf=g["bdf"],
            sid=g["sid"],
            vid=g["vid"],
            did=g["did"],
            cmd=g["cmd"],
            bme=int(g["bme"]),
            bar0=g["bar0"],
        )

    if smmu_m:
        g = smmu_m.groupdict()
        res.update(
            smmu_caps_ok=(int(g["smmuen"]) == 0 and int(g["s1p"]) == 1 and int(g["gran4k"]) == 1
                          and int(g["dma"]) == 0 and int(g["writes"]) == 0),
            smmu_base=g["base"],
            idr0=g["idr0"],
            idr1=g["idr1"],
            idr5=g["idr5"],
            smmuen=int(g["smmuen"]),
            s1p=int(g["s1p"]),
            gran4k=int(g["gran4k"]),
            dma=int(g["dma"]),
            writes=int(g["writes"]),
        )

    if neg_m:
        g = neg_m.groupdict()
        res.update(
            control_rejected=(int(g["dma"]) == 0 and int(g["writes"]) == 0),
            control_reason=g["reason"],
            dma=int(g["dma"]),
            writes=int(g["writes"]),
        )

    if expect_smmu:
        res["phase_3c2a_passed"] = bool(
            res["edu_found"] and res["bme"] == 0 and res["smmu_caps_ok"] and not res["control_rejected"]
        )
    else:
        res["phase_3c2a_negative_passed"] = bool(
            res["edu_found"] and res["bme"] == 0 and res["control_rejected"] and not res["smmu_caps_ok"]
        )
    return res


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--stage-tree-copy", type=Path)
    ap.add_argument("--serial", type=Path)
    ap.add_argument("--expect-smmu", action="store_true")
    ap.add_argument("--expect-none", action="store_true")
    args = ap.parse_args()

    if args.stage_tree_copy:
        print(json.dumps(stage_tree(args.stage_tree_copy), indent=2))
        return 0
    if args.serial:
        expect = args.expect_smmu and not args.expect_none
        out = parse_serial(args.serial.read_text(errors="replace"), expect_smmu=expect)
        print(json.dumps(out, indent=2))
        return 0 if (out["phase_3c2a_passed"] if expect else out["phase_3c2a_negative_passed"]) else 1
    ap.error("Specify --stage-tree-copy or --serial")
    return 2


if __name__ == "__main__":
    raise SystemExit(main())
