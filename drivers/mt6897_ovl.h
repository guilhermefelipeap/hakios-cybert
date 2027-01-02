/*
 * mt6897_ovl.h — Real MMIO driver for MediaTek MT6897 DISP_OVL (0x14402000).
 *
 * Confirmed base address (docs/CYBERT-WIRING.md & TB375FC precedent):
 *   OVL0: 0x14402000 (two-pipe OVL flipping proven on TB375FC).
 *
 * Supports:
 *   - Reading back the raw OVL L0 device address (not necessarily a CPU PA).
 *   - Updating L0 framebuffer address, pitch, and source dimensions for
 *     GOP-style double-buffered page flips.
 *
 * Register offsets are parameterized via struct mt6897_ovl_layout (MT68xx
 * DISP_OVL family defaults; confirm exact MT6897 offsets against vendor
 * mtk_disp_ovl before hardware writes).
 *
 * Cross-compiled for AArch64 and verified with mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_OVL_H
#define MT6897_OVL_H

#include <stdint.h>

#define MT6897_OVL0_BASE        0x14402000u
#define CYBERT_PANEL_WIDTH      1220u
#define CYBERT_PANEL_HEIGHT     2712u

struct mt6897_ovl_layout {
    uintptr_t base;          /* e.g. 0x14402000 */
    uint32_t  en_off;        /* DISP_REG_OVL_EN */
    uint32_t  src_con_off;   /* DISP_REG_OVL_SRC_CON (layer enable mask) */
    uint32_t  roi_size_off;  /* DISP_REG_OVL_ROI_SIZE (H<<16 | W) */
    uint32_t  l0_srcsize;    /* DISP_REG_OVL_L0_SRC_SIZE (H<<16 | W) */
    uint32_t  l0_pitch;      /* DISP_REG_OVL_L0_PITCH (stride bytes) */
    uint32_t  l0_addr;       /* DISP_REG_OVL_L0_ADDR (device addr low 32b) */
    uint32_t  l0_addr_msb;   /* DISP_REG_OVL_L0_ADDR_MSB (device addr high bits, 0 if unused) */
};

extern const struct mt6897_ovl_layout mt6897_ovl0_default_layout;

/* Read-only: raw L0 device address (0 if invalid). Never a CPU PA proof. */
uint64_t mt6897_ovl_read_fb_addr(const struct mt6897_ovl_layout *l);

/* Read-only: return active L0 width/height from SRC_SIZE register. */
int mt6897_ovl_read_l0_size(const struct mt6897_ovl_layout *l,
                            uint32_t *out_w, uint32_t *out_h);

/* Read the same 16-bit byte pitch field used by mt6897_ovl_flip_l0. */
uint32_t mt6897_ovl_read_l0_pitch(const struct mt6897_ovl_layout *l);

/* Raw register primitive. Caller must independently establish translation,
 * cache maintenance, register layout and scanout lifetime before any real use.
 * The device address is not a CPU physical or virtual address. */
int mt6897_ovl_flip_l0(const struct mt6897_ovl_layout *l, uint64_t device_addr,
                       uint32_t stride_bytes);

#endif /* MT6897_OVL_H */
