/*
 * MT6897 SPMI/PMIC skeleton for cybert.
 *
 * From the vendor device tree (mt6897.dts, cybert-modules):
 *   spmi@1cc04000 (mediatek,mt6897-spmi)
 *     pmif     0x1cc04000 size 0x8ff
 *     spmimst  0x1cc01000 size 0x100
 *     pmif-p   0x1cc06000 size 0x8ff
 *     spmimst-p 0x1cc00000 size 0x100
 *   PMIC rail MT6368 (vtp supply, thermal via mt6368_adc),
 *   charger MT6375 (mt6375_chg), wireless CPS on I2C 0x38.
 *
 * First users: touch/display supplies, battery reading.
 * NOT RUN ON A PHONE. SPMI transaction format and PMIC register
 * map are TODO from source; prove in a workbench model first.
 * Charging control stays out until battery/thermal are proven:
 * read-only first, as on the TB375FC precedent.
 */
#ifndef MT6897_PMIC_H
#define MT6897_PMIC_H

#include <stdint.h>

#define MT6897_SPMI_PMIF_BASE    0x1cc04000u
#define MT6897_SPMI_SPMIMST_BASE 0x1cc01000u
#define MT6897_SPMI_PMIF_P_BASE  0x1cc06000u
#define MT6897_SPMI_SPMIMST_P_BASE 0x1cc00000u

/* Implemented in mt6897_pmic.c once the SPMI format is confirmed. */
int mt6897_spmi_read(unsigned slave, unsigned addr, uint8_t *out);
int mt6897_spmi_write(unsigned slave, unsigned addr, uint8_t value);
int cybert_battery_percent(int *percent); /* read-only */

#endif
