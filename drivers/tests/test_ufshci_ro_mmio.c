/*
 * Host mock-MMIO unit tests for mt6897_ufshci_ro.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_ufshci_ro.h"
#include "../mt6897_mmio.h"

/* Mock UFS 4.0 host controller: 32 slots (0x1f), 8 TM slots (0x7), 64-bit */
static uint32_t g_cap = 0x0107001fu;
static uint32_t g_ver = 0x00000400u;
static uint32_t g_hcs = UFSHCI_HCS_DP | UFSHCI_HCS_UCRDY;
static uint32_t g_hce = 0u;
static int g_hce_stuck = 0;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_CAP) return g_cap;
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_VER) return g_ver;
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_HCS) return g_hcs;
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_HCE) return g_hce_stuck ? 0u : g_hce;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_HCE)
        g_hce = val;
}

int main(void)
{
    struct mt6897_ufshci_info info;

    assert(mt6897_ufshci_probe_ro(0, &info) == -1);
    assert(mt6897_ufshci_probe_ro(MT6897_UFSHCI_BASE, 0) == -1);

    assert(mt6897_ufshci_probe_ro(MT6897_UFSHCI_BASE, &info) == 0);
    assert(info.version == 0x00000400u);
    assert(info.nutrs == 32u);
    assert(info.nutmrs == 8u);
    assert(info.addr64 == 1u);
    assert(info.device_present == 1u);
    assert(info.uic_ready == 1u);

    assert(mt6897_ufshci_is_link_ready(MT6897_UFSHCI_BASE) == 1);

    /* HCE enable */
    assert(mt6897_ufshci_enable_hce(MT6897_UFSHCI_BASE, 100) == 0);
    assert(g_hce == UFSHCI_HCE_ENABLE);

    /* Bounded timeout when HCE stays 0 */
    g_hce = 0u;
    g_hce_stuck = 1;
    assert(mt6897_ufshci_enable_hce(MT6897_UFSHCI_BASE, 10) == -1);
    g_hce_stuck = 0;

    /* Reject dead bus (0xffffffff version) */
    g_ver = 0xffffffffu;
    assert(mt6897_ufshci_probe_ro(MT6897_UFSHCI_BASE, &info) == -1);

    printf("mt6897_ufshci_ro MMIO mock tests OK\n");
    return 0;
}
