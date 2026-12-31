/*
 * mt6897_pmic_mmio.h — MT6363 (SID 4) & MT6368 (SID 5) SPMI PMIC driver.
 *
 * SPMI slave IDs confirmed from exact cybert A171VVH.36-27 stock base DTB
 * (vendor_boot.img, docs/CYBERT-WIRING.md):
 *   - SID 4: MT6363 main PMIC (pmic@4, includes mt6363-keys)
 *   - SID 5: MT6368 second PMIC (second_pmic@5, vtp touch supply)
 *   - SID 6, 7, 8: MT6319 extbucks
 *
 * Built on mt6897_spmi_mmio. Cross-compiled for AArch64 and verified with
 * mock MMIO in host tests; NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_PMIC_MMIO_H
#define MT6897_PMIC_MMIO_H

#include <stdint.h>
#include "mt6897_spmi_mmio.h"

#define MT6363_SPMI_SID         4u
#define MT6368_SPMI_SID         5u
#define MT6319_SPMI_SID_0       6u
#define MT6319_SPMI_SID_1       7u
#define MT6319_SPMI_SID_2       8u

/* MediaTek MT6363/MT6368 standard chip-ID registers (SWCID_L / SWCID_H) */
#define MT636X_REG_SWCID_L      0x0008u
#define MT636X_REG_SWCID_H      0x0009u

/* MT6363 TOPSTATUS (confirmed from Linux include/linux/mfd/mt6363/registers.h) */
#define MT6363_REG_TOPSTATUS    0x001eu
#define MT6363_PWRKEY_DEB_BIT   (1u << 1)

int mt6897_pmic_read_chip_id(const struct mt6897_spmi_layout *spmi,
                             uint8_t sid, uint16_t *out_id);
int mt6363_pwrkey_pressed(const struct mt6897_spmi_layout *spmi);

#endif /* MT6897_PMIC_MMIO_H */
