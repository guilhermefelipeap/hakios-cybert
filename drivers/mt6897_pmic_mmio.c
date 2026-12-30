/*
 * mt6897_pmic_mmio.c — MT6363 / MT6368 SPMI PMIC driver.
 */
#include "mt6897_pmic_mmio.h"

int mt6897_pmic_read_chip_id(const struct mt6897_spmi_layout *spmi,
                             uint8_t sid, uint16_t *out_id)
{
    if (!spmi || !out_id)
        return -1;
    uint8_t lo = 0, hi = 0;
    if (mt6897_spmi_read8(spmi, sid, MT636X_REG_SWCID_L, &lo) != 0)
        return -1;
    if (mt6897_spmi_read8(spmi, sid, MT636X_REG_SWCID_H, &hi) != 0)
        return -1;
    *out_id = (uint16_t)lo | ((uint16_t)hi << 8);
    return 0;
}

int mt6363_pwrkey_pressed(const struct mt6897_spmi_layout *spmi)
{
    if (!spmi)
        return -1;
    uint8_t sta = 0;
    if (mt6897_spmi_read8(spmi, MT6363_SPMI_SID, MT6363_REG_TOPSTATUS, &sta) != 0)
        return -1;
    /* Active-low debounce bit on MediaTek PMIC power key */
    return (sta & MT6363_PWRKEY_DEB_BIT) == 0u ? 1 : 0;
}
