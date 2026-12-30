/*
 * mt6897_psci.h — ARM PSCI 1.0 driver & MT6897 8-core MPIDR helper.
 *
 * MT6897 CPU topology (boards/cybert/soc.dtsi):
 *   8 cores (4x Cortex-A510 + 4x Cortex-A715), core-shift = 8:
 *   MPIDR Aff1 = 0..7 -> 0x000, 0x100, ..., 0x700; PSCI conduit = SMC.
 *
 * Supports SMC (MT6897 hardware), HVC (QEMU virt CI), and host mock mode.
 */
#ifndef MT6897_PSCI_H
#define MT6897_PSCI_H

#include <stdint.h>

#define PSCI_FN_VERSION         0x84000000ULL
#define PSCI_FN_CPU_OFF         0x84000002ULL
#define PSCI_FN_SYSTEM_OFF      0x84000008ULL
#define PSCI_FN_SYSTEM_RESET    0x84000009ULL
#define PSCI_FN64_CPU_ON        0xc4000003ULL
#define PSCI_FN64_AFFINITY_INFO 0xc4000004ULL

#define PSCI_RET_SUCCESS        0LL

#define MT6897_NUM_CORES        8u
#define MT6897_CORE_SHIFT       8u

enum mt6897_psci_conduit {
    MT6897_PSCI_SMC = 0,
    MT6897_PSCI_HVC = 1,
};

static inline uint64_t mt6897_core_mpidr(unsigned core_idx)
{
    return ((uint64_t)core_idx) << MT6897_CORE_SHIFT;
}

int64_t mt6897_psci_call(enum mt6897_psci_conduit conduit, uint64_t fid,
                         uint64_t a1, uint64_t a2, uint64_t a3);
uint32_t mt6897_psci_version(enum mt6897_psci_conduit conduit);
int64_t  mt6897_psci_cpu_on(enum mt6897_psci_conduit conduit,
                            uint64_t target_mpidr, uint64_t entry_pa,
                            uint64_t context_id);
void     mt6897_psci_cpu_off(enum mt6897_psci_conduit conduit);
void     mt6897_psci_system_reset(enum mt6897_psci_conduit conduit);
void     mt6897_psci_system_off(enum mt6897_psci_conduit conduit);

#endif /* MT6897_PSCI_H */
