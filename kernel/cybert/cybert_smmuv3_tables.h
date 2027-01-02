/*
 * cybert_smmuv3_tables.h — Freestanding ARM SMMUv3 (IHI 0070) Stream Table
 * Entry (STE), Context Descriptor (CD), 4 KiB Stage-1 page-table builder,
 * CMDQ command encoder, EVTQ decoder, and GERROR detector.
 *
 * Phase 3C.2B: host-tested table/queue manager ONLY (no MMIO writes,
 * no SMMUEN, no device DMA, not for physical MT6897 hardware).
 */
#ifndef CYBERT_SMMUV3_TABLES_H
#define CYBERT_SMMUV3_TABLES_H

#include <stdint.h>
#include <stddef.h>

/* Architectural descriptor sizes (bytes) */
#define CYBERT_SMMU_STE_BYTES       64u
#define CYBERT_SMMU_CD_BYTES        64u
#define CYBERT_SMMU_CMD_BYTES       16u
#define CYBERT_SMMU_EVT_BYTES       32u
#define CYBERT_SMMU_PAGE_BYTES      4096u
#define CYBERT_SMMU_PT_ENTRIES      512u

/* IOVA geometry: 34-bit aperture (matches Cybert DMA model cap) */
#define CYBERT_SMMU_IOVA_BITS       34u
#define CYBERT_SMMU_IOVA_LIMIT      (1ULL << CYBERT_SMMU_IOVA_BITS)
#define CYBERT_SMMU_T0SZ_34BIT      (64u - CYBERT_SMMU_IOVA_BITS) /* 30 */

/* OAS encoding from QEMU virt IDR5=0x74 -> OAS=4 (44-bit PA) */
#define CYBERT_SMMU_PA_BITS_44      44u
#define CYBERT_SMMU_PA_LIMIT_44     (1ULL << CYBERT_SMMU_PA_BITS_44)
#define CYBERT_SMMU_IPS_44BIT       4u

/* STE word 0 fields */
#define CYBERT_SMMU_STE0_V          (1ULL << 0)
#define CYBERT_SMMU_STE0_CFG_SHIFT  1u
#define CYBERT_SMMU_STE0_CFG_ABORT  0ULL
#define CYBERT_SMMU_STE0_CFG_BYPASS 4ULL
#define CYBERT_SMMU_STE0_CFG_S1     5ULL /* Stage 1 translate, S2 bypass */
#define CYBERT_SMMU_STE0_S1CTX_MASK 0x000ffffffffffc0ULL /* bits [51:6] */
/* STE word 1 fields */
#define CYBERT_SMMU_STE1_S1STALLD   (1ULL << 27)
#define CYBERT_SMMU_STE1_SH_ISH     (3ULL << 12)
#define CYBERT_SMMU_STE1_ALLOC_R    (1ULL << 8)
#define CYBERT_SMMU_STE1_STRW_NS_EL1 0ULL

/* CD word 0 fields (AArch64 Stage-1, 4 KiB TG0) */
#define CYBERT_SMMU_CD0_T0SZ_SHIFT  0u
#define CYBERT_SMMU_CD0_TG0_4K      (0ULL << 6)
#define CYBERT_SMMU_CD0_IRGN0_WB    (1ULL << 8)
#define CYBERT_SMMU_CD0_ORGN0_WB    (1ULL << 10)
#define CYBERT_SMMU_CD0_SH0_ISH     (3ULL << 12)
#define CYBERT_SMMU_CD0_EPD0        (1ULL << 14)
#define CYBERT_SMMU_CD0_EPD1        (1ULL << 30)
#define CYBERT_SMMU_CD0_V           (1ULL << 31)
#define CYBERT_SMMU_CD0_IPS_SHIFT   32u
#define CYBERT_SMMU_CD0_TBI0        (1ULL << 38)
#define CYBERT_SMMU_CD0_AA64        (1ULL << 41)
#define CYBERT_SMMU_CD0_R           (1ULL << 45)
#define CYBERT_SMMU_CD0_A           (1ULL << 46)
#define CYBERT_SMMU_CD0_ASET        (1ULL << 47)
#define CYBERT_SMMU_CD0_ASID_SHIFT  48u

/* Stage-1 AArch64 PTE fields */
#define CYBERT_PTE_VALID            (1ULL << 0)
#define CYBERT_PTE_TABLE            (1ULL << 1)
#define CYBERT_PTE_PAGE             (1ULL << 1)
#define CYBERT_PTE_ADDR_MASK        0x0000fffffffff000ULL /* [47:12] */
#define CYBERT_PTE_ATTR_NORMAL_WB   (1ULL << 2)           /* AttrIndx=1 */
#define CYBERT_PTE_AP_RW_EL1        (0ULL << 6)
#define CYBERT_PTE_AP_RO_EL1        (2ULL << 6)
#define CYBERT_PTE_SH_ISH           (3ULL << 8)
#define CYBERT_PTE_AF               (1ULL << 10)
#define CYBERT_PTE_UXN              (1ULL << 54)
#define CYBERT_PTE_PXN              (1ULL << 53)

/* CMDQ opcodes */
#define CYBERT_SMMU_CMD_CFGI_STE    0x03u
#define CYBERT_SMMU_CMD_CFGI_ALL    0x04u
#define CYBERT_SMMU_CMD_TLBI_NH_ALL 0x10u
#define CYBERT_SMMU_CMD_TLBI_NH_VA  0x12u
#define CYBERT_SMMU_CMD_SYNC        0x46u

struct cybert_smmu_ste {
    uint64_t w[8];
};

struct cybert_smmu_cd {
    uint64_t w[8];
};

struct cybert_smmu_cmd {
    uint64_t w[2];
};

struct cybert_smmu_evt {
    uint8_t  code;
    uint32_t sid;
    uint64_t iova;
    int      rnw;
    int      s2;
};

struct cybert_smmu_ring {
    uint32_t log2_size;
    uint32_t prod;
    uint32_t cons;
};

static inline int cybert_smmu_pa_valid(uint64_t pa, uint64_t align_mask)
{
    return pa != 0ULL && (pa & align_mask) == 0ULL && pa < CYBERT_SMMU_PA_LIMIT_44;
}

static inline int cybert_smmu_encode_ste_s1(
    uint64_t cd_pa,
    struct cybert_smmu_ste *out)
{
    if (!out || !cybert_smmu_pa_valid(cd_pa, 0x3fULL)) /* 64-byte aligned */
        return -1;
    for (unsigned i = 0; i < 8u; i++)
        out->w[i] = 0ULL;
    out->w[0] = CYBERT_SMMU_STE0_V
              | (CYBERT_SMMU_STE0_CFG_S1 << CYBERT_SMMU_STE0_CFG_SHIFT)
              | (cd_pa & CYBERT_SMMU_STE0_S1CTX_MASK);
    out->w[1] = CYBERT_SMMU_STE1_S1STALLD | CYBERT_SMMU_STE1_SH_ISH | CYBERT_SMMU_STE1_STRW_NS_EL1;
    return 0;
}

static inline int cybert_smmu_encode_cd_s1_4k(
    uint64_t ttb0_pa,
    uint16_t asid,
    struct cybert_smmu_cd *out)
{
    if (!out || !cybert_smmu_pa_valid(ttb0_pa, 0xfffULL)) /* 4 KiB aligned */
        return -1;
    for (unsigned i = 0; i < 8u; i++)
        out->w[i] = 0ULL;
    out->w[0] = ((uint64_t)CYBERT_SMMU_T0SZ_34BIT << CYBERT_SMMU_CD0_T0SZ_SHIFT)
              | CYBERT_SMMU_CD0_TG0_4K
              | CYBERT_SMMU_CD0_IRGN0_WB
              | CYBERT_SMMU_CD0_ORGN0_WB
              | CYBERT_SMMU_CD0_SH0_ISH
              | CYBERT_SMMU_CD0_EPD1
              | CYBERT_SMMU_CD0_V
              | ((uint64_t)CYBERT_SMMU_IPS_44BIT << CYBERT_SMMU_CD0_IPS_SHIFT)
              | CYBERT_SMMU_CD0_AA64
              | CYBERT_SMMU_CD0_R
              | CYBERT_SMMU_CD0_A
              | CYBERT_SMMU_CD0_ASET
              | ((uint64_t)asid << CYBERT_SMMU_CD0_ASID_SHIFT);
    /* TTB0 in word 1 (bits [51:4]) */
    out->w[1] = ttb0_pa & 0x000fffffffffff0ULL;
    /* MAIR0: Attr0 = Device-nGnRnE (0x00), Attr1 = Normal WB R/W (0xFF) */
    out->w[3] = 0x000000000000ff00ULL;
    return 0;
}

/* 34-bit IOVA with 4 KiB granule: L1 [33:30], L2 [29:21], L3 [20:12] */
static inline unsigned cybert_smmu_l1_idx(uint64_t iova) { return (unsigned)((iova >> 30) & 0x00fULL); }
static inline unsigned cybert_smmu_l2_idx(uint64_t iova) { return (unsigned)((iova >> 21) & 0x1ffULL); }
static inline unsigned cybert_smmu_l3_idx(uint64_t iova) { return (unsigned)((iova >> 12) & 0x1ffULL); }

static inline int cybert_smmu_make_table_pte(uint64_t next_tbl_pa, uint64_t *out_pte)
{
    if (!out_pte || !cybert_smmu_pa_valid(next_tbl_pa, 0xfffULL))
        return -1;
    *out_pte = (next_tbl_pa & CYBERT_PTE_ADDR_MASK) | CYBERT_PTE_TABLE | CYBERT_PTE_VALID;
    return 0;
}

static inline int cybert_smmu_map_4k_l3(
    uint64_t *l3_table,
    uint64_t iova,
    uint64_t pa,
    int writable)
{
    if (!l3_table)
        return -1;
    if (iova >= CYBERT_SMMU_IOVA_LIMIT || (iova & 0xfffULL) != 0ULL)
        return -1;
    if (!cybert_smmu_pa_valid(pa, 0xfffULL))
        return -1;
    if (iova == pa)
        return -1; /* Phase 3C.2B requires non-identity IOVAs */

    unsigned idx = cybert_smmu_l3_idx(iova);
    if (l3_table[idx] & CYBERT_PTE_VALID)
        return -1; /* Reject duplicate/overwrite without explicit unmap */

    uint64_t ap = writable ? CYBERT_PTE_AP_RW_EL1 : CYBERT_PTE_AP_RO_EL1;
    l3_table[idx] = (pa & CYBERT_PTE_ADDR_MASK)
                  | CYBERT_PTE_ATTR_NORMAL_WB
                  | ap
                  | CYBERT_PTE_SH_ISH
                  | CYBERT_PTE_AF
                  | CYBERT_PTE_UXN
                  | CYBERT_PTE_PXN
                  | CYBERT_PTE_PAGE
                  | CYBERT_PTE_VALID;
    return 0;
}

static inline int cybert_smmu_unmap_4k_l3(uint64_t *l3_table, uint64_t iova)
{
    if (!l3_table || iova >= CYBERT_SMMU_IOVA_LIMIT || (iova & 0xfffULL) != 0ULL)
        return -1;
    unsigned idx = cybert_smmu_l3_idx(iova);
    if (!(l3_table[idx] & CYBERT_PTE_VALID))
        return -1; /* Double-unmap rejected */
    l3_table[idx] = 0ULL;
    return 0;
}

static inline int cybert_smmu_cmd_cfgi_ste(uint32_t sid, struct cybert_smmu_cmd *out)
{
    if (!out)
        return -1;
    out->w[0] = (uint64_t)CYBERT_SMMU_CMD_CFGI_STE | ((uint64_t)sid << 32);
    out->w[1] = 0ULL; /* Leaf=0 */
    return 0;
}

static inline int cybert_smmu_cmd_tlbi_nh_va(uint16_t asid, uint64_t iova, struct cybert_smmu_cmd *out)
{
    if (!out || iova >= CYBERT_SMMU_IOVA_LIMIT || (iova & 0xfffULL) != 0ULL)
        return -1;
    out->w[0] = (uint64_t)CYBERT_SMMU_CMD_TLBI_NH_VA | ((uint64_t)asid << 48);
    out->w[1] = iova & CYBERT_PTE_ADDR_MASK;
    return 0;
}

static inline int cybert_smmu_cmd_sync(struct cybert_smmu_cmd *out)
{
    if (!out)
        return -1;
    out->w[0] = (uint64_t)CYBERT_SMMU_CMD_SYNC | (1ULL << 12); /* CS=SIG_IRQ or SIG_SEV; 0=none */
    out->w[1] = 0ULL;
    return 0;
}

/* Queue wrap-bit helpers (IHI 0070 circular queue semantics) */
static inline int cybert_smmu_ring_full(const struct cybert_smmu_ring *r)
{
    uint32_t n = 1u << r->log2_size;
    return ((r->prod ^ r->cons) == n);
}

static inline int cybert_smmu_ring_empty(const struct cybert_smmu_ring *r)
{
    return (r->prod == r->cons);
}

static inline uint32_t cybert_smmu_ring_index(const struct cybert_smmu_ring *r, uint32_t ptr)
{
    return ptr & ((1u << r->log2_size) - 1u);
}

static inline void cybert_smmu_ring_advance_prod(struct cybert_smmu_ring *r)
{
    uint32_t mask = (1u << (r->log2_size + 1u)) - 1u;
    r->prod = (r->prod + 1u) & mask;
}

static inline void cybert_smmu_ring_advance_cons(struct cybert_smmu_ring *r)
{
    uint32_t mask = (1u << (r->log2_size + 1u)) - 1u;
    r->cons = (r->cons + 1u) & mask;
}

static inline void cybert_smmu_decode_evt(const uint64_t raw[4], struct cybert_smmu_evt *out)
{
    out->code = (uint8_t)(raw[0] & 0xffULL);
    out->sid  = (uint32_t)(raw[0] >> 32);
    out->s2   = (int)((raw[1] >> 7) & 1ULL);
    out->rnw  = (int)((raw[1] >> 1) & 1ULL);
    out->iova = raw[2];
}

static inline uint32_t cybert_smmu_active_gerrors(uint32_t gerror, uint32_t gerrorn)
{
    return gerror ^ gerrorn;
}

#endif /* CYBERT_SMMUV3_TABLES_H */
