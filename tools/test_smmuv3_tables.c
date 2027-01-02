/*
 * Host unit tests for cybert_smmuv3_tables.h (Phase 3C.2B).
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../kernel/cybert/cybert_smmuv3_tables.h"

int main(void)
{
    /* 1. STE encoding + alignment/OAS rejection */
    struct cybert_smmu_ste ste;
    assert(cybert_smmu_encode_ste_s1(0ULL, &ste) == -1);
    assert(cybert_smmu_encode_ste_s1(0x41000010ULL, &ste) == -1); /* misaligned */
    assert(cybert_smmu_encode_ste_s1(1ULL << 45, &ste) == -1);    /* exceeds 44-bit OAS */
    assert(cybert_smmu_encode_ste_s1(0x41000040ULL, &ste) == 0);
    assert((ste.w[0] & 1ULL) == 1ULL);
    assert(((ste.w[0] >> 1) & 7ULL) == CYBERT_SMMU_STE0_CFG_S1);
    assert((ste.w[0] & CYBERT_SMMU_STE0_S1CTX_MASK) == 0x41000040ULL);

    /* 2. CD encoding (34-bit IOVA, 4 KiB TG0, 44-bit IPS) */
    struct cybert_smmu_cd cd;
    assert(cybert_smmu_encode_cd_s1_4k(0x42000100ULL, 1u, &cd) == -1); /* not 4K aligned */
    assert(cybert_smmu_encode_cd_s1_4k(0x42000000ULL, 0x123u, &cd) == 0);
    assert((cd.w[0] & 0x3fULL) == CYBERT_SMMU_T0SZ_34BIT);
    assert((cd.w[0] & CYBERT_SMMU_CD0_V) != 0);
    assert((cd.w[0] & CYBERT_SMMU_CD0_AA64) != 0);
    assert(((cd.w[0] >> CYBERT_SMMU_CD0_ASID_SHIFT) & 0xffffULL) == 0x123ULL);
    assert(cd.w[1] == 0x42000000ULL);

    /* 3. Stage-1 L1/L2/L3 indexing + map/unmap + negative checks */
    assert(cybert_smmu_l1_idx(0xfffff000ULL) == 3u);
    assert(cybert_smmu_l2_idx(0xfffff000ULL) == 511u);
    assert(cybert_smmu_l3_idx(0xfffff000ULL) == 511u);

    uint64_t tbl_pte = 0;
    assert(cybert_smmu_make_table_pte(0x43000000ULL, &tbl_pte) == 0);
    assert((tbl_pte & 3ULL) == 3ULL);
    assert((tbl_pte & CYBERT_PTE_ADDR_MASK) == 0x43000000ULL);

    static uint64_t l3[CYBERT_SMMU_PT_ENTRIES];
    memset(l3, 0, sizeof(l3));

    /* Reject identity, out-of-aperture, unaligned */
    assert(cybert_smmu_map_4k_l3(l3, 0x44000000ULL, 0x44000000ULL, 0) == -1);
    assert(cybert_smmu_map_4k_l3(l3, 1ULL << 34, 0x44000000ULL, 0) == -1);
    assert(cybert_smmu_map_4k_l3(l3, 0xfffff004ULL, 0x44000000ULL, 0) == -1);

    /* Valid non-identity RO + RW mappings (matching Phase 3C.1 IOVA shape) */
    assert(cybert_smmu_map_4k_l3(l3, 0xfffff000ULL, 0x4390c000ULL, 0) == 0);
    assert(cybert_smmu_map_4k_l3(l3, 0xffffe000ULL, 0x4539b000ULL, 1) == 0);
    assert((l3[511] & CYBERT_PTE_ADDR_MASK) == 0x4390c000ULL);
    assert((l3[511] & CYBERT_PTE_AP_RO_EL1) == CYBERT_PTE_AP_RO_EL1);
    assert((l3[510] & CYBERT_PTE_ADDR_MASK) == 0x4539b000ULL);
    assert((l3[510] & CYBERT_PTE_AP_RO_EL1) == 0ULL);

    /* Reject duplicate map without unmap */
    assert(cybert_smmu_map_4k_l3(l3, 0xfffff000ULL, 0x46000000ULL, 0) == -1);

    /* Unmap + reject double unmap */
    assert(cybert_smmu_unmap_4k_l3(l3, 0xfffff000ULL) == 0);
    assert(l3[511] == 0ULL);
    assert(cybert_smmu_unmap_4k_l3(l3, 0xfffff000ULL) == -1);
    assert(cybert_smmu_unmap_4k_l3(l3, 0xffffe000ULL) == 0);
    assert(l3[510] == 0ULL);

    /* 4. CMDQ encoders */
    struct cybert_smmu_cmd cmd;
    assert(cybert_smmu_cmd_cfgi_ste(0x8u, &cmd) == 0);
    assert((cmd.w[0] & 0xffULL) == CYBERT_SMMU_CMD_CFGI_STE && (cmd.w[0] >> 32) == 0x8ULL);
    assert(cybert_smmu_cmd_tlbi_nh_va(0x123u, 0xfffff000ULL, &cmd) == 0);
    assert((cmd.w[0] & 0xffULL) == CYBERT_SMMU_CMD_TLBI_NH_VA && cmd.w[1] == 0xfffff000ULL);
    assert(cybert_smmu_cmd_sync(&cmd) == 0 && (cmd.w[0] & 0xffULL) == CYBERT_SMMU_CMD_SYNC);

    /* 5. Circular queue wrap-bit full/empty semantics (size 4) */
    struct cybert_smmu_ring ring = { 2u, 0u, 0u };
    assert(cybert_smmu_ring_empty(&ring));
    for (int i = 0; i < 4; i++) {
        assert(!cybert_smmu_ring_full(&ring));
        cybert_smmu_ring_advance_prod(&ring);
    }
    assert(cybert_smmu_ring_full(&ring));
    assert(cybert_smmu_ring_index(&ring, ring.prod) == 0u);
    cybert_smmu_ring_advance_cons(&ring);
    assert(!cybert_smmu_ring_full(&ring) && !cybert_smmu_ring_empty(&ring));

    /* 6. EVTQ decode + GERROR toggle */
    uint64_t raw_evt[4] = { 0x10ULL | (0x8ULL << 32), (1ULL << 1), 0xffffd000ULL, 0ULL };
    struct cybert_smmu_evt evt;
    cybert_smmu_decode_evt(raw_evt, &evt);
    assert(evt.code == 0x10u && evt.sid == 0x8u && evt.rnw == 1 && evt.s2 == 0 && evt.iova == 0xffffd000ULL);
    assert(cybert_smmu_active_gerrors(0x05u, 0x01u) == 0x04u);

    printf("Cybert SMMUv3 tables/CMDQ/EVTQ/GERROR host tests: OK\n");
    return 0;
}
