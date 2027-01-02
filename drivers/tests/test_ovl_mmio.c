/*
 * Host mock-MMIO unit tests for mt6897_ovl.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_ovl.h"
#include "../mt6897_mmio.h"

static uint32_t g_l0_srcsize = (CYBERT_PANEL_HEIGHT << 16) | CYBERT_PANEL_WIDTH;
static uint32_t g_l0_pitch = CYBERT_PANEL_WIDTH * 4u;
static uint32_t g_l0_addr = 0x7e000000u;
static uint32_t g_l0_msb = 0x1u; /* 0x1_7e00_0000 (36-bit device-address encoding test) */
static unsigned g_writes;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    const struct mt6897_ovl_layout *l = &mt6897_ovl0_default_layout;
    if (addr == l->base + l->l0_srcsize) return g_l0_srcsize;
    if (addr == l->base + l->l0_pitch)   return g_l0_pitch;
    if (addr == l->base + l->l0_addr)    return g_l0_addr;
    if (addr == l->base + l->l0_addr_msb) return g_l0_msb;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    ++g_writes;
    const struct mt6897_ovl_layout *l = &mt6897_ovl0_default_layout;
    if (addr == l->base + l->l0_pitch)    g_l0_pitch = val;
    if (addr == l->base + l->l0_addr)     g_l0_addr = val;
    if (addr == l->base + l->l0_addr_msb) g_l0_msb = val;
}

int main(void)
{
    const struct mt6897_ovl_layout *l = &mt6897_ovl0_default_layout;
    uint32_t w = 0, h = 0;

    /* Read back raw device address & panel dimensions (no PA inference). */
    assert(mt6897_ovl_read_fb_addr(l) == 0x17e000000ULL);
    assert(mt6897_ovl_read_l0_size(l, &w, &h) == 0);
    assert(w == CYBERT_PANEL_WIDTH && h == CYBERT_PANEL_HEIGHT);

    /* Reject bad alignments/bounds */
    assert(mt6897_ovl_flip_l0(l, 0ULL, 4880u) == -1);
    assert(mt6897_ovl_flip_l0(l, 0x7e000004ULL, 4880u) == -1); /* not 64B aligned */
    assert(mt6897_ovl_flip_l0(l, 0x7e000000ULL, 4881u) == -1); /* stride not 4B aligned */
    struct mt6897_ovl_layout narrow = *l;
    narrow.l0_addr_msb = 0;
    assert(mt6897_ovl_flip_l0(&narrow, 0x180000000ULL, 4880u) == -1);
    narrow = *l;
    narrow.l0_addr = 0;
    assert(mt6897_ovl_flip_l0(&narrow, 0x80000000ULL, 4880u) == -1);
    assert(g_writes == 0);

    /* Valid 64B-aligned flip */
    assert(mt6897_ovl_flip_l0(l, 0x280000000ULL, 4880u) == 0);
    assert(mt6897_ovl_read_fb_addr(l) == 0x280000000ULL);
    assert(g_l0_pitch == 4880u);

    printf("mt6897_ovl MMIO mock tests OK\n");
    return 0;
}
