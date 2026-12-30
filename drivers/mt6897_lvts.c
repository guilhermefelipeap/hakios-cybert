/*
 * mt6897_lvts.c — Real MMIO LVTS thermal guard driver for MT6897.
 */
#include "mt6897_lvts.h"
#include "mt6897_mmio.h"

/*
 * Representative MediaTek LVTS calibration defaults (confirm exact efuse
 * golden_raw from nvmem/efuse on the physical unit before relying on absolute C).
 */
const struct mt6897_lvts_cal mt6897_lvts_default_cal = {
    .coeff_a       = -250460,
    .golden_temp_c = 50,
    .golden_raw    = 50000,
};

int32_t mt6897_lvts_raw_to_mc(uint32_t raw, const struct mt6897_lvts_cal *cal)
{
    if (!cal || cal->golden_raw <= 0)
        return 0;

    /*
     * Linearized MediaTek LVTS formula around golden point:
     *   temp_mc = golden_temp_c * 1000 + ((raw - golden_raw) * coeff_a) / 4096
     */
    int64_t diff = (int64_t)(int32_t)raw - (int64_t)cal->golden_raw;
    int64_t delta_mc = (diff * (int64_t)cal->coeff_a) / 4096LL;
    return cal->golden_temp_c * 1000 + (int32_t)delta_mc;
}

int mt6897_lvts_read_sensor_mc(uintptr_t base, unsigned sensor_idx,
                               const struct mt6897_lvts_cal *cal,
                               int32_t *out_mc)
{
    if (base == 0 || sensor_idx >= MT6897_LVTS_NUM_SENSORS || !cal || !out_mc)
        return -1;

    uint32_t reg = mt6897_mmio_read32(base + LVTS_MSR0_OFF +
                                      (uintptr_t)sensor_idx * LVTS_MSR_STRIDE);
    if ((reg & LVTS_MSR_VALID_BIT) == 0u)
        return -1;

    uint32_t raw = reg & LVTS_MSR_DATA_MASK;
    if (raw == 0u)
        return -1;

    *out_mc = mt6897_lvts_raw_to_mc(raw, cal);
    return 0;
}

int mt6897_lvts_max_temp_mc(uintptr_t base, const struct mt6897_lvts_cal *cal,
                            int32_t *out_max_mc)
{
    if (!out_max_mc)
        return -1;

    int found = 0;
    int32_t max_mc = -100000;
    for (unsigned i = 0; i < MT6897_LVTS_NUM_SENSORS; i++) {
        int32_t t = 0;
        if (mt6897_lvts_read_sensor_mc(base, i, cal, &t) == 0) {
            if (!found || t > max_mc)
                max_mc = t;
            found = 1;
        }
    }
    if (!found)
        return -1;

    *out_max_mc = max_mc;
    return 0;
}

int mt6897_lvts_is_overtemp(uintptr_t base, const struct mt6897_lvts_cal *cal,
                            int32_t trip_mc)
{
    int32_t max_mc = 0;
    if (mt6897_lvts_max_temp_mc(base, cal, &max_mc) != 0)
        return 0;
    return (max_mc >= trip_mc) ? 1 : 0;
}
