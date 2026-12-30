/*
 * mt6897_toprgu.c — Real MMIO driver for MediaTek MT6897 TOPRGU watchdog.
 */
#include "mt6897_toprgu.h"
#include "mt6897_mmio.h"

int mt6897_toprgu_arm(uintptr_t base, unsigned timeout_sec)
{
    if (base == 0 || timeout_sec < TOPRGU_MIN_TIMEOUT_SEC ||
        timeout_sec > TOPRGU_MAX_TIMEOUT_SEC) {
        return -1;
    }

    /*
     * TOPRGU WDT_LENGTH:
     *   bits [15:5] = timeout count (1 tick = 15.625 ms, 64 ticks/sec -> sec << 6)
     *   bits [3:0]  = key (0x08)
     * Clamp to 11-bit max (0x7ff) before shifting into bits [15:5].
     */
    uint32_t ticks = (uint32_t)timeout_sec * 64u;
    if (ticks > 0x7ffu)
        ticks = 0x7ffu;

    uint32_t length_reg = (ticks << 5) | TOPRGU_WDT_LENGTH_KEY;

    /* Program length, reload counter, then enable preloader-proven auto-return mode */
    mt6897_mmio_write32(base + TOPRGU_WDT_LENGTH, length_reg);
    mt6897_mmio_write32(base + TOPRGU_WDT_RESTART, TOPRGU_WDT_RESTART_KEY);
    mt6897_mmio_write32(base + TOPRGU_WDT_MODE,
                        TOPRGU_WDT_MODE_KEY | TOPRGU_MODE_AUTO_RETURN_VAL);
    mt6897_mmio_barrier();
    return 0;
}

void mt6897_toprgu_kick(uintptr_t base)
{
    if (base == 0)
        return;
    mt6897_mmio_write32(base + TOPRGU_WDT_RESTART, TOPRGU_WDT_RESTART_KEY);
    mt6897_mmio_barrier();
}

void mt6897_toprgu_disable(uintptr_t base)
{
    if (base == 0)
        return;
    uint32_t mode = mt6897_mmio_read32(base + TOPRGU_WDT_MODE);
    mode &= ~TOPRGU_WDT_MODE_EN;
    mt6897_mmio_write32(base + TOPRGU_WDT_MODE, TOPRGU_WDT_MODE_KEY | (mode & 0xffffu));
    mt6897_mmio_barrier();
}

uint32_t mt6897_toprgu_status(uintptr_t base)
{
    if (base == 0)
        return 0;
    return mt6897_mmio_read32(base + TOPRGU_WDT_STATUS);
}

void mt6897_toprgu_swrst(uintptr_t base)
{
    if (base == 0)
        return;
    mt6897_mmio_write32(base + TOPRGU_WDT_MODE,
                        TOPRGU_WDT_MODE_KEY | TOPRGU_MODE_AUTO_RETURN_VAL);
    mt6897_mmio_barrier();
    mt6897_mmio_write32(base + TOPRGU_WDT_SWRST, TOPRGU_WDT_SWRST_KEY);
    mt6897_mmio_barrier();
}
