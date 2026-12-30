/*
 * Host mock-MMIO unit tests for mt6897_lvts.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_lvts.h"
#include "../mt6897_mmio.h"

static uint32_t g_msr[4] = {
    LVTS_MSR_VALID_BIT | 50000u, /* 50.0 C */
    LVTS_MSR_VALID_BIT | 49800u, /* ~62.2 C */
    LVTS_MSR_VALID_BIT | 50200u, /* ~37.8 C */
    0u,                          /* invalid sensor */
};

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    for (unsigned i = 0; i < 4u; i++) {
        if (addr == MT6897_LVTS_BASE + LVTS_MSR0_OFF + (uintptr_t)i * LVTS_MSR_STRIDE)
            return g_msr[i];
    }
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val) { (void)addr; (void)val; }

int main(void)
{
    int32_t mc = 0;

    /* Golden raw count -> exactly 50000 mC */
    assert(mt6897_lvts_read_sensor_mc(MT6897_LVTS_BASE, 0, &mt6897_lvts_default_cal, &mc) == 0);
    assert(mc == 50000);

    /* Invalid sensor (valid bit 0) rejected */
    assert(mt6897_lvts_read_sensor_mc(MT6897_LVTS_BASE, 3, &mt6897_lvts_default_cal, &mc) == -1);

    /* Max temp across sensors 0..2 is sensor 1 (~62 C, below 95 C trip) */
    assert(mt6897_lvts_max_temp_mc(MT6897_LVTS_BASE, &mt6897_lvts_default_cal, &mc) == 0);
    assert(mc > 60000 && mc < 65000);
    assert(mt6897_lvts_is_overtemp(MT6897_LVTS_BASE, &mt6897_lvts_default_cal,
                                   CYBERT_THERMAL_TRIP_MC) == 0);

    /* Simulate overtemp on sensor 2 (lower raw count = hotter) -> trips 95 C guard */
    g_msr[2] = LVTS_MSR_VALID_BIT | 49100u; /* ~105 C */
    assert(mt6897_lvts_is_overtemp(MT6897_LVTS_BASE, &mt6897_lvts_default_cal,
                                   CYBERT_THERMAL_TRIP_MC) == 1);

    printf("mt6897_lvts thermal guard MMIO mock tests OK\n");
    return 0;
}
