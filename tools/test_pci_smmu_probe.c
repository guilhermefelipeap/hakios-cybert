/*
 * Host unit tests for cybert_pci_smmu_probe.h (Phase 3C.2A).
 */
#include <assert.h>
#include <stdio.h>
#include "../kernel/cybert/cybert_pci_smmu_probe.h"

int main(void)
{
    struct cybert_pci_dev_info edu = { 0 };
    assert(cybert_pci_ecam_offset(0, 1, 0, 0x00) == 0x8000u);
    assert(cybert_pci_bdf_to_sid(0, 1, 0) == 0x8u);

    /* Empty slot must be rejected */
    assert(cybert_pci_decode_hdr(0, 2, 0, 0xffffffffu, 0, 0, 0, 0, &edu) == -1);
    assert(cybert_pci_decode_hdr(0, 2, 0, 0x00000000u, 0, 0, 0, 0, &edu) == -1);

    /* Valid EDU (1234:11e8) with BME disabled */
    uint32_t edu_id = ((uint32_t)0x11e8u << 16) | 0x1234u;
    assert(cybert_pci_decode_hdr(0, 1, 0, edu_id, 0x00100002u, 0x00ff0010u, 0x00000000u, 0x10000000u, &edu) == 0);
    assert(edu.vendor_id == 0x1234u && edu.device_id == 0x11e8u);
    assert(edu.stream_id == 0x8u && edu.bus_master_en == 0 && edu.bar0_raw == 0x10000000u);
    assert(cybert_pci_is_edu_safe(&edu) == 1);

    /* Unexpected device ID must be rejected */
    struct cybert_pci_dev_info other = { 0 };
    assert(cybert_pci_decode_hdr(0, 1, 0, 0x99998086u, 0x0u, 0x0u, 0x0u, 0x0u, &other) == 0);
    assert(cybert_pci_is_edu_safe(&other) == 0);

    /* EDU with Bus Master Enable set MUST be rejected */
    struct cybert_pci_dev_info bme = { 0 };
    assert(cybert_pci_decode_hdr(0, 1, 0, edu_id, 0x00000006u, 0x0u, 0x0u, 0x10000000u, &bme) == 0);
    assert(bme.bus_master_en == 1 && cybert_pci_is_edu_safe(&bme) == 0);

    /* SMMUv3 capability decoding */
    struct cybert_smmu_caps c = { 0 };
    assert(cybert_smmu_decode_caps(0u, 0, 0, 0, 0, 0, &c) == -1);
    assert(cybert_smmu_decode_caps(0xffffffffu, 0, 0, 0, 0, 0, &c) == -1);
    /* S1P=1, S2P=1, TTF=2 (AArch64), COHACC=1, SIDSIZE=16, GRAN4K=1, OAS=5, SMMUEN=0 */
    uint32_t idr0 = 0x1bU; /* S2P|S1P|(2<<2)|COHACC */
    uint32_t idr1 = 16u;
    uint32_t idr5 = (1u << 4) | 5u;
    assert(cybert_smmu_decode_caps(idr0, idr1, idr5, 0x43b12345u, 0u, 0u, &c) == 0);
    assert(c.s1p == 1u && c.s2p == 1u && c.ttf == 2u && c.cohacc == 1u && c.sidsize == 16u && c.gran4k == 1u && c.smmuen == 0u);
    assert(cybert_smmu_caps_safe_idle(&c) == 1);

    /* SMMUEN=1 MUST fail idle check */
    assert(cybert_smmu_decode_caps(idr0, idr1, idr5, 0x43b12345u, 1u, 1u, &c) == 0);
    assert(cybert_smmu_caps_safe_idle(&c) == 0);

    printf("Cybert PCI/SMMUv3 read-only decoder tests: OK\n");
    return 0;
}
