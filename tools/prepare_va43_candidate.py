#!/usr/bin/env python3
"""Prepare a hash-pinned, opt-in XNU translation-geometry experiment."""
import argparse
import difflib
import hashlib
import json
from pathlib import Path

REFERENCE = "895311456d31c56e67449d66860d04efa4b0d287fe1f37629bf3aae1d175cbeb"


def once(text, old, new):
    if text.count(old) != 1:
        raise ValueError(f"Expected exactly one source anchor: {old[:100]!r}")
    return text.replace(old, new, 1)


def build_changes(review):
    manifest = json.loads((review / "source-review.json").read_text())
    if manifest["reference_kernel_sha256"] != REFERENCE:
        raise ValueError("Unexpected reference kernel")
    hashes = {row["path"]: row["sha256"] for row in manifest["files"]}
    changes = {}

    def source(name):
        data = (review / name).read_bytes()
        if hashlib.sha256(data).hexdigest() != hashes[name]:
            raise ValueError(f"Review hash mismatch: {name}")
        return data.decode()

    def edit(name, transform):
        old = source(name)
        changes[name] = old, transform(old)

    edit("pexpert/pexpert/arm64/BCM2837.h", lambda s: once(s,
        "#define __ARM64_PMAP_SUBPAGE_L1__ 1\n",
        "#define __ARM64_PMAP_SUBPAGE_L1__ 1\n"
        "#if defined(CYBERT_VA43_USER)\n#define ARM_PARAMETERIZED_PMAP 1\n#endif\n"))

    edit("osfmk/arm64/proc_reg.h", lambda s: once(s,
        "#define TCR_EL1_16KB (TCR_EL1_BASE | (T1SZ_BOOT << TCR_T1SZ_SHIFT) | (TCR_TG0_GRANULE_16KB))\n",
        "#define TCR_EL1_16KB (TCR_EL1_BASE | (T1SZ_BOOT << TCR_T1SZ_SHIFT) | (TCR_TG0_GRANULE_16KB))\n"
        "\n#if defined(CYBERT_VA43_USER)\n"
        "#if !ARM_PARAMETERIZED_PMAP || __ARM_MIXED_PAGE_SIZE__ || __ARM_16K_PG__ || CONFIG_SPTM || XNU_MONITOR || __ARM_KERNEL_PROTECT__\n"
        "#error CYBERT_VA43_USER requires generic non-monitor 4K parameterized pmap\n#endif\n"
        "#if T0SZ_BOOT != 26 || T1SZ_BOOT != 26\n#error Unexpected CYBERT bootstrap geometry\n#endif\n"
        "#define CYBERT_T0SZ_USER 21ULL\n"
        "#define CYBERT_TCR_EL1_USER43 ((TCR_EL1_4KB & ~(TCR_T0SZ_MASK << TCR_T0SZ_SHIFT)) | (CYBERT_T0SZ_USER << TCR_T0SZ_SHIFT))\n"
        "#endif\n"))

    def pmap(s):
        s = once(s, "#if __ARM_MIXED_PAGE_SIZE__\n\t.pta_tcr_value  = TCR_EL1_4KB,",
                 "#if __ARM_MIXED_PAGE_SIZE__ || defined(CYBERT_VA43_USER)\n\t.pta_tcr_value  = TCR_EL1_4KB,")
        start = s.index("const struct page_table_attr pmap_pt_attr_4k = {")
        end = s.index("\n};", start) + 3
        attr = s[start:end].replace("const struct page_table_attr pmap_pt_attr_4k", "static const struct page_table_attr cybert_pt_attr_user43")
        attr = once(attr, "(T0SZ_BOOT - 16) / 9", "PMAP_TT_L0_LEVEL")
        attr = attr.replace("TCR_EL1_4KB", "CYBERT_TCR_EL1_USER43")
        s = s[:end] + "\n\n#if defined(CYBERT_VA43_USER)\n" + attr + "\n#endif\n" + s[end:]
        s = once(s, "struct pmap\t kernel_pmap_store MARK_AS_PMAP_DATA;" if "struct pmap\t kernel_pmap_store MARK_AS_PMAP_DATA;" in s else "struct pmap     kernel_pmap_store MARK_AS_PMAP_DATA;",
                 "#if defined(CYBERT_VA43_USER)\nstruct pmap kernel_pmap_store MARK_AS_PMAP_DATA = { .pmap_pt_attr = &pmap_pt_attr_4k };\n#else\nstruct pmap     kernel_pmap_store MARK_AS_PMAP_DATA;\n#endif")
        s = once(s, "\tp->pmap_pt_attr = native_pt_attr;", "#if defined(CYBERT_VA43_USER)\n\tp->pmap_pt_attr = &cybert_pt_attr_user43;\n#else\n\tp->pmap_pt_attr = native_pt_attr;\n#endif")
        s = once(s, "#if __ARM_MIXED_PAGE_SIZE__\n\tif ((pmap != kernel_pmap) && (pmap_get_pt_attr(pmap)->pta_tcr_value != get_tcr())) {",
                 "#if defined(CYBERT_VA43_USER)\n\t/* Never reinterpret a populated TTBR0 with a different root level. */\n\tif (ARM_PTE_T0SZ(get_tcr()) != CYBERT_T0SZ_USER) {\n\t\tif (!pmap_user_ttb_is_clear()) {\n\t\t\tpmap_clear_user_ttb_internal();\n\t\t}\n\t\tflush_core_tlb_async();\n\t\tsync_tlb_flush_local();\n\t\tset_tcr((get_tcr() & ~(TCR_T0SZ_MASK << TCR_T0SZ_SHIFT)) | (CYBERT_T0SZ_USER << TCR_T0SZ_SHIFT));\n\t\tflush_core_tlb_async();\n\t\tsync_tlb_flush_local();\n\t}\n#elif __ARM_MIXED_PAGE_SIZE__\n\tif ((pmap != kernel_pmap) && (pmap_get_pt_attr(pmap)->pta_tcr_value != get_tcr())) {")
        s = once(s, "#if __ARM_MIXED_PAGE_SIZE__\n\tif (pt_attr->pta_tcr_value != get_tcr()) {",
                 "#if defined(CYBERT_VA43_USER)\n\tif (ARM_PTE_T0SZ(get_tcr()) != CYBERT_T0SZ_USER) {\n\t\tbreak_before_make = true;\n\t}\n#elif __ARM_MIXED_PAGE_SIZE__\n\tif (pt_attr->pta_tcr_value != get_tcr()) {")
        s = once(s, "pmap_user_va_bits(pmap_t pmap __unused)\n{\n#if __ARM_MIXED_PAGE_SIZE__",
                 "pmap_user_va_bits(pmap_t pmap __unused)\n{\n#if __ARM_MIXED_PAGE_SIZE__ || defined(CYBERT_VA43_USER)")
        return s

    edit("osfmk/arm/pmap/pmap.c", pmap)
    edit("osfmk/arm64/arm_vm_init.c", lambda s: once(s,
        "\tset_mmu_ttb(invalid_ttep & TTBR_BADDR_MASK);\n\n\tflush_mmu_tlb();\n\tkva_active = TRUE;",
        "\tset_mmu_ttb(invalid_ttep & TTBR_BADDR_MASK);\n\n\tflush_mmu_tlb();\n#if defined(CYBERT_VA43_USER)\n\tset_tcr((get_tcr() & ~(TCR_T0SZ_MASK << TCR_T0SZ_SHIFT)) | (CYBERT_T0SZ_USER << TCR_T0SZ_SHIFT));\n\tflush_mmu_tlb();\n#endif\n\tkva_active = TRUE;"))
    edit("osfmk/arm/arm_init.c", lambda s: once(s,
        "\twfe_timeout_init();\n\n\tpmap_clear_user_ttb();\n\tflush_mmu_tlb();\n#endif",
        "\twfe_timeout_init();\n\n\tpmap_clear_user_ttb();\n\tflush_mmu_tlb();\n#if defined(CYBERT_VA43_USER)\n\tset_tcr((get_tcr() & ~(TCR_T0SZ_MASK << TCR_T0SZ_SHIFT)) | (CYBERT_T0SZ_USER << TCR_T0SZ_SHIFT));\n\tflush_mmu_tlb();\n#endif\n#endif"))
    return changes


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("review", type=Path)
    ap.add_argument("--apply-copy", type=Path)
    args = ap.parse_args()
    changes = build_changes(args.review)
    if args.apply_copy:
        dest = args.apply_copy.resolve()
        if dest.name != "xnu" or not dest.parent.name.startswith("cybert-xnu-arm64e-") or (dest / "BUILD").exists():
            ap.error("Expected fresh isolated XNU copy without BUILD")
        for name, (old, _) in changes.items():
            target = dest / name
            if target.resolve() != target or target.read_bytes() != old.encode():
                raise ValueError(f"Copy differs from reviewed source: {name}")
        for name, (_, new) in changes.items():
            (dest / name).write_bytes(new.encode())
    for name, (old, new) in changes.items():
        print("".join(difflib.unified_diff(old.splitlines(True), new.splitlines(True),
                    fromfile=f"a/{name}", tofile=f"b/{name}")), end="")


if __name__ == "__main__":
    main()
