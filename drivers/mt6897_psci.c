/*
 * mt6897_psci.c — ARM PSCI 1.0 driver.
 */
#include "mt6897_psci.h"

#ifdef MT6897_PSCI_MOCK
extern int64_t mt6897_psci_mock_call(enum mt6897_psci_conduit conduit,
                                     uint64_t fid, uint64_t a1,
                                     uint64_t a2, uint64_t a3);
#endif

int64_t mt6897_psci_call(enum mt6897_psci_conduit conduit, uint64_t fid,
                         uint64_t a1, uint64_t a2, uint64_t a3)
{
#ifdef MT6897_PSCI_MOCK
    return mt6897_psci_mock_call(conduit, fid, a1, a2, a3);
#elif defined(__aarch64__)
    register uint64_t x0 __asm__("x0") = fid;
    register uint64_t x1 __asm__("x1") = a1;
    register uint64_t x2 __asm__("x2") = a2;
    register uint64_t x3 __asm__("x3") = a3;
    if (conduit == MT6897_PSCI_HVC) {
        __asm__ volatile("hvc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "memory");
    } else {
        __asm__ volatile("smc #0" : "+r"(x0) : "r"(x1), "r"(x2), "r"(x3) : "memory");
    }
    return (int64_t)x0;
#else
    (void)conduit; (void)fid; (void)a1; (void)a2; (void)a3;
    return -1;
#endif
}

uint32_t mt6897_psci_version(enum mt6897_psci_conduit conduit)
{
    return (uint32_t)mt6897_psci_call(conduit, PSCI_FN_VERSION, 0, 0, 0);
}

int64_t mt6897_psci_cpu_on(enum mt6897_psci_conduit conduit,
                           uint64_t target_mpidr, uint64_t entry_pa,
                           uint64_t context_id)
{
    if (entry_pa == 0ULL)
        return -1;
    return mt6897_psci_call(conduit, PSCI_FN64_CPU_ON,
                            target_mpidr, entry_pa, context_id);
}

void mt6897_psci_cpu_off(enum mt6897_psci_conduit conduit)
{
    (void)mt6897_psci_call(conduit, PSCI_FN_CPU_OFF, 0, 0, 0);
}

void mt6897_psci_system_reset(enum mt6897_psci_conduit conduit)
{
    (void)mt6897_psci_call(conduit, PSCI_FN_SYSTEM_RESET, 0, 0, 0);
}

void mt6897_psci_system_off(enum mt6897_psci_conduit conduit)
{
    (void)mt6897_psci_call(conduit, PSCI_FN_SYSTEM_OFF, 0, 0, 0);
}
