/*
 * mt6897_timer.c — ARMv8 Generic Timer driver.
 *
 * Supports -DMT6897_TIMER_MOCK=1 on host tests so ticks/freq can be simulated
 * deterministically without AArch64 system registers.
 */
#include "mt6897_timer.h"

#ifdef MT6897_TIMER_MOCK
extern uint64_t mt6897_timer_mock_freq(void);
extern uint64_t mt6897_timer_mock_ticks(void);
#endif

uint64_t mt6897_timer_freq_hz(void)
{
#ifdef MT6897_TIMER_MOCK
    return mt6897_timer_mock_freq();
#elif defined(__aarch64__)
    uint64_t v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
#else
    return 13000000ULL;
#endif
}

uint64_t mt6897_timer_ticks(void)
{
#ifdef MT6897_TIMER_MOCK
    return mt6897_timer_mock_ticks();
#elif defined(__aarch64__)
    uint64_t v;
    __asm__ volatile("isb; mrs %0, cntpct_el0" : "=r"(v));
    return v;
#else
    return 0ULL;
#endif
}

uint64_t mt6897_timer_ticks_to_us(uint64_t ticks, uint64_t freq_hz)
{
    if (freq_hz == 0ULL)
        return 0ULL;
    uint64_t sec = ticks / freq_hz;
    uint64_t rem = ticks % freq_hz;
    return sec * 1000000ULL + (rem * 1000000ULL) / freq_hz;
}

uint64_t mt6897_timer_us_to_ticks(uint64_t us, uint64_t freq_hz)
{
    if (freq_hz == 0ULL)
        return 0ULL;
    uint64_t sec = us / 1000000ULL;
    uint64_t rem = us % 1000000ULL;
    return sec * freq_hz + (rem * freq_hz) / 1000000ULL;
}

void mt6897_delay_us(uint64_t us)
{
    uint64_t freq = mt6897_timer_freq_hz();
    if (freq == 0ULL || us == 0ULL)
        return;

    uint64_t start = mt6897_timer_ticks();
    uint64_t wait_ticks = mt6897_timer_us_to_ticks(us, freq);
    if (wait_ticks == 0ULL)
        wait_ticks = 1ULL;

    /* Bounded spin guard so a frozen counter in misconfigured HW cannot hang */
    uint64_t guard = 0;
    while ((mt6897_timer_ticks() - start) < wait_ticks) {
        if (++guard > 0x10000000ULL)
            break;
    }
}
