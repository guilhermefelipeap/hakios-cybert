/*
 * Host unit tests for mt6897_timer.c (13 MHz MT6897 systimer + 62.5 MHz QEMU).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_timer.h"

static uint64_t g_freq = 13000000ULL;
static uint64_t g_ticks = 1000ULL;

uint64_t mt6897_timer_mock_freq(void) { return g_freq; }
uint64_t mt6897_timer_mock_ticks(void)
{
    g_ticks += 1300ULL; /* +100 us per read at 13 MHz */
    return g_ticks;
}

int main(void)
{
    /* Exact 13 MHz MT6897 conversions */
    assert(mt6897_timer_us_to_ticks(1000000ULL, 13000000ULL) == 13000000ULL);
    assert(mt6897_timer_us_to_ticks(5000000ULL, 13000000ULL) == 65000000ULL);
    assert(mt6897_timer_ticks_to_us(13000000ULL, 13000000ULL) == 1000000ULL);
    assert(mt6897_timer_ticks_to_us(65000ULL, 13000000ULL) == 5000ULL);

    /* Zero frequency safety */
    assert(mt6897_timer_ticks_to_us(100ULL, 0ULL) == 0ULL);
    assert(mt6897_timer_us_to_ticks(100ULL, 0ULL) == 0ULL);

    /* Delay advances mock counter by at least 1 ms (13000 ticks) */
    uint64_t before = g_ticks;
    mt6897_delay_us(1000ULL);
    assert((g_ticks - before) >= 13000ULL);

    printf("mt6897_timer host tests OK\n");
    return 0;
}
