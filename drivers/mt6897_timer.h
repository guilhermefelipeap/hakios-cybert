/*
 * mt6897_timer.h — ARMv8 Generic Timer driver (CNTFREQ_EL0 / CNTPCT_EL0).
 *
 * 100% ARMv8 Architecture standard; MT6897 systimer runs at 13 MHz
 * (boards/cybert/soc.dtsi). Used for deterministic delays (e.g. holding
 * fbdiag output on screen before auto-reboot) and early bring-up timing.
 *
 * Cross-compiled for AArch64 and verified with host unit tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_TIMER_H
#define MT6897_TIMER_H

#include <stdint.h>

uint64_t mt6897_timer_freq_hz(void);
uint64_t mt6897_timer_ticks(void);
uint64_t mt6897_timer_ticks_to_us(uint64_t ticks, uint64_t freq_hz);
uint64_t mt6897_timer_us_to_ticks(uint64_t us, uint64_t freq_hz);
void     mt6897_delay_us(uint64_t us);

#endif /* MT6897_TIMER_H */
