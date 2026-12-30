/*
 * mt6897_ufshci_ro.c — Read-only JEDEC JESD223 UFSHCI MMIO driver for MT6897.
 */
#include "mt6897_ufshci_ro.h"
#include "mt6897_mmio.h"

int mt6897_ufshci_probe_ro(uintptr_t base, struct mt6897_ufshci_info *out)
{
    if (base == 0 || out == 0)
        return -1;

    uint32_t cap = mt6897_mmio_read32(base + UFSHCI_REG_CAP);
    uint32_t ver = mt6897_mmio_read32(base + UFSHCI_REG_VER);
    uint32_t hcs = mt6897_mmio_read32(base + UFSHCI_REG_HCS);

    if (ver == 0u || ver == 0xffffffffu)
        return -1;

    out->cap = cap;
    out->version = ver;
    out->hcs = hcs;
    out->nutrs = (uint8_t)((cap & 0x1fu) + 1u);
    out->nutmrs = (uint8_t)(((cap >> 16) & 0x7u) + 1u);
    out->addr64 = (uint8_t)((cap >> 24) & 0x1u);
    out->device_present = (uint8_t)((hcs & UFSHCI_HCS_DP) ? 1u : 0u);
    out->uic_ready = (uint8_t)((hcs & UFSHCI_HCS_UCRDY) ? 1u : 0u);
    return 0;
}

int mt6897_ufshci_enable_hce(uintptr_t base, unsigned poll_limit)
{
    if (base == 0 || poll_limit == 0)
        return -1;

    /* Reset controller (HCE=0) only if currently disabled, else enable */
    if ((mt6897_mmio_read32(base + UFSHCI_REG_HCE) & UFSHCI_HCE_ENABLE) == 0u) {
        mt6897_mmio_write32(base + UFSHCI_REG_HCE, UFSHCI_HCE_ENABLE);
        mt6897_mmio_barrier();
    }

    for (unsigned i = 0; i < poll_limit; i++) {
        if ((mt6897_mmio_read32(base + UFSHCI_REG_HCE) & UFSHCI_HCE_ENABLE) != 0u)
            return 0;
    }
    return -1;
}

int mt6897_ufshci_dme_linkstartup(uintptr_t base, unsigned poll_limit)
{
    if (base == 0 || poll_limit == 0)
        return -1;

    /* Wait for UIC Command Ready (HCS.UCRDY) */
    unsigned ready = 0;
    for (unsigned i = 0; i < poll_limit; i++) {
        if ((mt6897_mmio_read32(base + UFSHCI_REG_HCS) & UFSHCI_HCS_UCRDY) != 0u) {
            ready = 1;
            break;
        }
    }
    if (!ready)
        return -2;

    /* Clear stale UCCS, issue JEDEC DME_LINKSTARTUP (0x16) */
    mt6897_mmio_write32(base + UFSHCI_REG_IS, UFSHCI_IS_UCCS);
    mt6897_mmio_write32(base + UFSHCI_REG_UICCMDARG1, 0u);
    mt6897_mmio_write32(base + UFSHCI_REG_UICCMDARG2, 0u);
    mt6897_mmio_write32(base + UFSHCI_REG_UICCMDARG3, 0u);
    mt6897_mmio_write32(base + UFSHCI_REG_UICCMD, UFSHCI_UIC_DME_LINKSTARTUP);
    mt6897_mmio_barrier();

    for (unsigned i = 0; i < poll_limit; i++) {
        if ((mt6897_mmio_read32(base + UFSHCI_REG_IS) & UFSHCI_IS_UCCS) != 0u) {
            mt6897_mmio_write32(base + UFSHCI_REG_IS, UFSHCI_IS_UCCS);
            uint32_t err = mt6897_mmio_read32(base + UFSHCI_REG_UICCMDARG2) & 0xffu;
            if (err != 0u)
                return -3;
            uint32_t hcs = mt6897_mmio_read32(base + UFSHCI_REG_HCS);
            return ((hcs & UFSHCI_HCS_DP) != 0u) ? 0 : -4;
        }
    }
    return -5;
}

int mt6897_ufshci_is_link_ready(uintptr_t base)
{
    if (base == 0)
        return -1;
    uint32_t hcs = mt6897_mmio_read32(base + UFSHCI_REG_HCS);
    uint32_t want = UFSHCI_HCS_DP | UFSHCI_HCS_UCRDY;
    return ((hcs & want) == want) ? 1 : 0;
}
