/*
 * Host mock-MMIO unit tests for mt6897_toprgu.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../mt6897_toprgu.h"
#include "../mt6897_mmio.h"

struct mmio_op {
    uintptr_t addr;
    uint32_t  val;
};

static struct mmio_op g_writes[32];
static size_t g_nwrites;
static uint32_t g_mock_mode = 0x007du;
static uint32_t g_mock_status = 0x80000000u;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE)
        return g_mock_mode;
    if (addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_STATUS)
        return g_mock_status;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    assert(g_nwrites < 32);
    g_writes[g_nwrites].addr = addr;
    g_writes[g_nwrites].val  = val;
    g_nwrites++;
    if (addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE)
        g_mock_mode = val & 0xffffu;
}

int main(void)
{
    /* Reject invalid args */
    assert(mt6897_toprgu_arm(0, 10) == -1);
    assert(mt6897_toprgu_arm(MT6897_TOPRGU_BASE, 0) == -1);
    assert(mt6897_toprgu_arm(MT6897_TOPRGU_BASE, 32) == -1);

    /* Arm for 10 s: 10*64 = 640 ticks -> (640 << 5) | 0x8 = 0x5008 */
    g_nwrites = 0;
    assert(mt6897_toprgu_arm(MT6897_TOPRGU_BASE, 10) == 0);
    assert(g_nwrites == 3);
    assert(g_writes[0].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_LENGTH);
    assert(g_writes[0].val  == ((640u << 5) | TOPRGU_WDT_LENGTH_KEY));
    assert(g_writes[1].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_RESTART);
    assert(g_writes[1].val  == TOPRGU_WDT_RESTART_KEY);
    assert(g_writes[2].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE);
    assert(g_writes[2].val  == (TOPRGU_WDT_MODE_KEY | TOPRGU_MODE_AUTO_RETURN_VAL));

    /* Kick */
    g_nwrites = 0;
    mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
    assert(g_nwrites == 1);
    assert(g_writes[0].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_RESTART);
    assert(g_writes[0].val  == TOPRGU_WDT_RESTART_KEY);

    /* Disable clears bit 0 while keeping key */
    g_nwrites = 0;
    mt6897_toprgu_disable(MT6897_TOPRGU_BASE);
    assert(g_nwrites == 1);
    assert(g_writes[0].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE);
    assert(g_writes[0].val  == (TOPRGU_WDT_MODE_KEY | 0x007cu));

    /* Status read */
    assert(mt6897_toprgu_status(MT6897_TOPRGU_BASE) == g_mock_status);

    /* Software reset writes auto-return mode then SWRST key */
    g_nwrites = 0;
    mt6897_toprgu_swrst(MT6897_TOPRGU_BASE);
    assert(g_nwrites == 2);
    assert(g_writes[0].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE);
    assert(g_writes[0].val  == (TOPRGU_WDT_MODE_KEY | TOPRGU_MODE_AUTO_RETURN_VAL));
    assert(g_writes[1].addr == MT6897_TOPRGU_BASE + TOPRGU_WDT_SWRST);
    assert(g_writes[1].val  == TOPRGU_WDT_SWRST_KEY);

    printf("mt6897_toprgu MMIO mock tests OK\n");
    return 0;
}
