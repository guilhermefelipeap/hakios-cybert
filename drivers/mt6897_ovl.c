/*
 * mt6897_ovl.c — Real MMIO driver for MediaTek MT6897 DISP_OVL.
 */
#include "mt6897_ovl.h"
#include "mt6897_mmio.h"

/*
 * Standard MediaTek DISP_OVL register offsets (MT68xx family;
 * cross-check against mtk_disp_ovl for MT6897 before hardware writes).
 */
const struct mt6897_ovl_layout mt6897_ovl0_default_layout = {
    .base         = MT6897_OVL0_BASE,
    .en_off       = 0x000cu,
    .src_con_off  = 0x002cu,
    .roi_size_off = 0x0020u,
    .l0_srcsize   = 0x0038u,
    .l0_pitch     = 0x0044u,
    .l0_addr      = 0x0f40u,
    .l0_addr_msb  = 0x0f4cu,
};

uint64_t mt6897_ovl_read_fb_addr(const struct mt6897_ovl_layout *l)
{
    if (!l || l->base == 0)
        return 0ULL;

    uint32_t lo = mt6897_mmio_read32(l->base + l->l0_addr);
    uint64_t hi = 0ULL;
    if (l->l0_addr_msb != 0u) {
        uint32_t msb = mt6897_mmio_read32(l->base + l->l0_addr_msb) & 0x0fu;
        hi = (uint64_t)msb << 32;
    }
    return hi | (uint64_t)lo;
}

int mt6897_ovl_read_l0_size(const struct mt6897_ovl_layout *l,
                            uint32_t *out_w, uint32_t *out_h)
{
    if (!l || l->base == 0 || !out_w || !out_h)
        return -1;

    uint32_t sz = mt6897_mmio_read32(l->base + l->l0_srcsize);
    uint32_t w = sz & 0x1fffu;
    uint32_t h = (sz >> 16) & 0x1fffu;
    if (w == 0u || h == 0u)
        return -1;

    *out_w = w;
    *out_h = h;
    return 0;
}

uint32_t mt6897_ovl_read_l0_pitch(const struct mt6897_ovl_layout *l)
{
    if (!l || !l->base || !l->l0_pitch)
        return 0;
    return mt6897_mmio_read32(l->base + l->l0_pitch) & 0xffffu;
}

int mt6897_ovl_flip_l0(const struct mt6897_ovl_layout *l, uint64_t device_addr,
                       uint32_t stride_bytes)
{
    if (!l || l->base == 0 || !l->l0_pitch || !l->l0_addr || device_addr == 0ULL)
        return -1;
    /* Candidate device register encoding: 64-byte aligned, at most 36 bits. */
    if ((device_addr & 0x3fULL) != 0ULL || (device_addr >> 36) != 0ULL)
        return -1;
    /* A layout without an MSB register cannot represent a >32-bit address. */
    if (!l->l0_addr_msb && (device_addr >> 32) != 0ULL)
        return -1;
    if (stride_bytes < 64u || (stride_bytes & 0x3u) != 0u || stride_bytes > 0xffffu)
        return -1;

    mt6897_mmio_write32(l->base + l->l0_pitch, stride_bytes & 0xffffu);
    mt6897_mmio_write32(l->base + l->l0_addr, (uint32_t)(device_addr & 0xffffffffULL));
    if (l->l0_addr_msb != 0u) {
        uint32_t hi = (uint32_t)((device_addr >> 32) & 0x0fu);
        mt6897_mmio_write32(l->base + l->l0_addr_msb, hi);
    }
    mt6897_mmio_barrier();
    return 0;
}
