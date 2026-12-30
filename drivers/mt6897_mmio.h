/*
 * mt6897_mmio.h — Minimal 32-bit MMIO abstraction for MT6897 drivers.
 *
 * - On bare-metal AArch64 (default): volatile MMIO access with dsb/isb.
 * - On host tests (-DMT6897_MMIO_MOCK=1): delegates to mock hooks so
 *   exact register addresses, values, and ordering can be asserted.
 */
#ifndef MT6897_MMIO_H
#define MT6897_MMIO_H

#include <stdint.h>

#ifdef MT6897_MMIO_MOCK

uint32_t mt6897_mmio_read32(uintptr_t addr);
void     mt6897_mmio_write32(uintptr_t addr, uint32_t val);
static inline void mt6897_mmio_barrier(void) {}

#else

static inline uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    uint32_t v = *(const volatile uint32_t *)addr;
#if defined(__aarch64__)
    __asm__ volatile("dsb ld" ::: "memory");
#endif
    return v;
}

static inline void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
#if defined(__aarch64__)
    __asm__ volatile("dsb st" ::: "memory");
#endif
    *(volatile uint32_t *)addr = val;
}

static inline void mt6897_mmio_barrier(void)
{
#if defined(__aarch64__)
    __asm__ volatile("dsb sy; isb" ::: "memory");
#endif
}

#endif /* MT6897_MMIO_MOCK */

#endif /* MT6897_MMIO_H */
