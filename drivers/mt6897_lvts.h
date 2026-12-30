/*
 * mt6897_lvts.h — Real MMIO LVTS thermal guard driver for MT6897 (0x10315000).
 *
 * Base address confirmed from both exact cybert A171VVH.36-27 stock base DTB
 * (/soc/lvts@10315000, mediatek,mt6897-lvts) and TB375FC MT6897 precedent.
 *
 * Reads LVTSMSR0..3 sensor raw counts, converts to millicelsius using
 * calibrated golden/offset parameters, and flags thermal trip above
 * CYBERT_THERMAL_TRIP_MC (95 C) to protect the SoC during early bring-up.
 *
 * Cross-compiled for AArch64 and verified with mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_LVTS_H
#define MT6897_LVTS_H

#include <stdint.h>

#define MT6897_LVTS_BASE        0x10315000u
#define MT6897_LVTS_NUM_SENSORS 4u

/* Standard MediaTek LVTS controller measurement registers (MSR0..3) */
#define LVTS_MSR0_OFF           0x0090u
#define LVTS_MSR_STRIDE         0x0004u
#define LVTS_MSR_DATA_MASK      0x0000ffffu
#define LVTS_MSR_VALID_BIT      (1u << 16)

/* Safety trip threshold: 95.0 C (95000 millicelsius) */
#define CYBERT_THERMAL_TRIP_MC  95000

struct mt6897_lvts_cal {
    int32_t coeff_a;       /* MediaTek LVTS slope (e.g. -250460) */
    int32_t golden_temp_c; /* Golden calibration temp in C (e.g. 50) */
    int32_t golden_raw;    /* Efuse golden raw count (e.g. 50000) */
};

extern const struct mt6897_lvts_cal mt6897_lvts_default_cal;

int32_t mt6897_lvts_raw_to_mc(uint32_t raw, const struct mt6897_lvts_cal *cal);
int     mt6897_lvts_read_sensor_mc(uintptr_t base, unsigned sensor_idx,
                                   const struct mt6897_lvts_cal *cal,
                                   int32_t *out_mc);
int     mt6897_lvts_max_temp_mc(uintptr_t base, const struct mt6897_lvts_cal *cal,
                                int32_t *out_max_mc);
int     mt6897_lvts_is_overtemp(uintptr_t base, const struct mt6897_lvts_cal *cal,
                                int32_t trip_mc);

#endif /* MT6897_LVTS_H */
