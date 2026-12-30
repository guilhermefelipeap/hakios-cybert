/*
 * Host unit tests for mt6897_psci.c (MT6897 8-core MPIDR + PSCI 1.0 calls).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_psci.h"

static uint64_t g_last_fid, g_last_a1, g_last_a2, g_last_a3;
static enum mt6897_psci_conduit g_last_conduit;

int64_t mt6897_psci_mock_call(enum mt6897_psci_conduit conduit, uint64_t fid,
                              uint64_t a1, uint64_t a2, uint64_t a3)
{
    g_last_conduit = conduit;
    g_last_fid = fid;
    g_last_a1 = a1;
    g_last_a2 = a2;
    g_last_a3 = a3;
    if (fid == PSCI_FN_VERSION)
        return 0x00010000LL; /* PSCI 1.0 */
    return PSCI_RET_SUCCESS;
}

int main(void)
{
    /* Verify MT6897 core-shift = 8 MPIDR mapping */
    assert(mt6897_core_mpidr(0) == 0x000ULL);
    assert(mt6897_core_mpidr(3) == 0x300ULL);
    assert(mt6897_core_mpidr(7) == 0x700ULL);

    assert(mt6897_psci_version(MT6897_PSCI_SMC) == 0x00010000u);
    assert(g_last_conduit == MT6897_PSCI_SMC);

    /* Reject null entry */
    assert(mt6897_psci_cpu_on(MT6897_PSCI_SMC, mt6897_core_mpidr(4), 0ULL, 4ULL) == -1);

    /* Bring up MT6897 big core 4 (MPIDR 0x400) */
    assert(mt6897_psci_cpu_on(MT6897_PSCI_SMC, mt6897_core_mpidr(4),
                              0x40001000ULL, 4ULL) == PSCI_RET_SUCCESS);
    assert(g_last_fid == PSCI_FN64_CPU_ON);
    assert(g_last_a1 == 0x400ULL);
    assert(g_last_a2 == 0x40001000ULL);
    assert(g_last_a3 == 4ULL);

    mt6897_psci_system_reset(MT6897_PSCI_SMC);
    assert(g_last_fid == PSCI_FN_SYSTEM_RESET);

    printf("mt6897_psci 1.0 + 8-core MPIDR tests OK\n");
    return 0;
}
