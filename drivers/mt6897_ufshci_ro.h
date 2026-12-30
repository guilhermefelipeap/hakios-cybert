/*
 * mt6897_ufshci_ro.h — Read-only JEDEC JESD223 UFSHCI MMIO driver for MT6897.
 *
 * Confirmed MT6897 base (boards/cybert/soc.dtsi, vendor DTB, TB375FC precedent):
 *   ufshci@112b0000
 *
 * Strictly read-only bring-up (Phase 5 rule): probes capabilities, version,
 * link/device status, and HCE readiness without issuing any media write.
 *
 * Cross-compiled for AArch64 and verified with mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_UFSHCI_RO_H
#define MT6897_UFSHCI_RO_H

#include <stdint.h>

#define MT6897_UFSHCI_BASE          0x112b0000u

/* Standard JEDEC JESD223 UFSHCI register offsets */
#define UFSHCI_REG_CAP              0x0000u
#define UFSHCI_REG_VER              0x0008u
#define UFSHCI_REG_IS               0x0020u
#define UFSHCI_REG_HCS              0x0030u
#define UFSHCI_REG_HCE              0x0034u
#define UFSHCI_REG_UECPA            0x0038u
#define UFSHCI_REG_UICCMD           0x0090u
#define UFSHCI_REG_UICCMDARG1       0x0094u
#define UFSHCI_REG_UICCMDARG2       0x0098u
#define UFSHCI_REG_UICCMDARG3       0x009cu

/* HCS status bits */
#define UFSHCI_HCS_DP               (1u << 0) /* Device Present */
#define UFSHCI_HCS_UTRLRDY          (1u << 1)
#define UFSHCI_HCS_UTMRLRDY         (1u << 2)
#define UFSHCI_HCS_UCRDY            (1u << 3) /* UIC Command Ready */

/* IS status bits */
#define UFSHCI_IS_UCCS              (1u << 10) /* UIC Command Completion Status */

/* JEDEC UniPro DME opcodes */
#define UFSHCI_UIC_DME_LINKSTARTUP  0x16u

/* HCE enable bit */
#define UFSHCI_HCE_ENABLE           (1u << 0)

struct mt6897_ufshci_info {
    uint32_t cap;
    uint32_t version;
    uint32_t hcs;
    uint8_t  nutrs;        /* Number of UTP Transfer Request Slots (1..32) */
    uint8_t  nutmrs;       /* Number of UTP Task Management Request Slots (1..8) */
    uint8_t  addr64;       /* 64-bit addressing supported */
    uint8_t  device_present;
    uint8_t  uic_ready;
};

int mt6897_ufshci_probe_ro(uintptr_t base, struct mt6897_ufshci_info *out);
int mt6897_ufshci_enable_hce(uintptr_t base, unsigned poll_limit);
int mt6897_ufshci_dme_linkstartup(uintptr_t base, unsigned poll_limit);
int mt6897_ufshci_is_link_ready(uintptr_t base);

#endif /* MT6897_UFSHCI_RO_H */
