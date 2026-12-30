/*
 * mt6897_toprgu.h — Real MMIO driver for MediaTek MT6897 TOPRGU watchdog.
 *
 * Base address: 0x1c00a000 (confirmed from MT6897 DTB & TB375FC precedent).
 * Auto-return mode pattern: 0x2200007d (proven on TB375FC; 0x81 hangs).
 *
 * Built for AArch64 and verified against mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_TOPRGU_H
#define MT6897_TOPRGU_H

#include <stdint.h>

#define MT6897_TOPRGU_BASE          0x1c00a000u

/* Standard MediaTek TOPRGU register offsets */
#define TOPRGU_WDT_MODE             0x0000u
#define TOPRGU_WDT_LENGTH           0x0004u
#define TOPRGU_WDT_RESTART          0x0008u
#define TOPRGU_WDT_STATUS           0x000cu
#define TOPRGU_WDT_SWRST            0x0014u

/* Write-protect keys */
#define TOPRGU_WDT_MODE_KEY         0x22000000u
#define TOPRGU_WDT_LENGTH_KEY       0x00000008u
#define TOPRGU_WDT_RESTART_KEY      0x00001971u
#define TOPRGU_WDT_SWRST_KEY        0x00001209u

/* Mode bits */
#define TOPRGU_WDT_MODE_EN          (1u << 0)
#define TOPRGU_MODE_AUTO_RETURN_VAL 0x0000007du

/* Timeout bounds (seconds): TOPRGU length field is 11 bits (~31 s max per reload) */
#define TOPRGU_MIN_TIMEOUT_SEC      1u
#define TOPRGU_MAX_TIMEOUT_SEC      31u

int      mt6897_toprgu_arm(uintptr_t base, unsigned timeout_sec);
void     mt6897_toprgu_kick(uintptr_t base);
void     mt6897_toprgu_disable(uintptr_t base);
uint32_t mt6897_toprgu_status(uintptr_t base);
void     mt6897_toprgu_swrst(uintptr_t base);

#endif /* MT6897_TOPRGU_H */
