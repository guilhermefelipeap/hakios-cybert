/*
 * mt6897_mali_csf.h — ARM Mali-G615 MC6 (Valhall v11, CSF) GPU probe & status
 * MMIO driver for MT6897 (Phase 6 bring-up foundation).
 *
 * Confirmed MT6897 GPU/GPUEB addresses (TB375FC MT6897_HARDWARE.md, SoC-shared):
 *   - Mali-G615 MMIO: 0x13000000 (size 0x480000)
 *   - GPUEB (power/DVFS): 0x13c00000, mbox 0x13c62000, MFG_RPC 0x13f90000
 *   - IRQs (DT SPI): GPU 584, MMU 585, JOB 586, EVENT 587, PWR 588
 *
 * Register offsets follow the public ARM Mali Valhall/CSF Architecture
 * specification (same register map as Mesa Panthor).
 *
 * Cross-compiled for AArch64 and verified with mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_MALI_CSF_H
#define MT6897_MALI_CSF_H

#include <stdint.h>

#define MT6897_MALI_GPU_BASE    0x13000000u
#define MT6897_MALI_GPU_SIZE    0x00480000u
#define MT6897_GPUEB_BASE       0x13c00000u
#define MT6897_GPUEB_MBOX_BASE  0x13c62000u
#define MT6897_MFG_RPC_BASE     0x13f90000u

/* Standard ARM Mali Valhall/CSF register offsets */
#define MALI_GPU_ID             0x0000u
#define MALI_L2_FEATURES        0x0004u
#define MALI_TILER_FEATURES     0x000cu
#define MALI_MEM_FEATURES       0x0010u
#define MALI_MMU_FEATURES       0x0014u
#define MALI_GPU_IRQ_RAWSTAT    0x0020u
#define MALI_GPU_IRQ_CLEAR      0x0024u
#define MALI_GPU_IRQ_MASK       0x0028u
#define MALI_GPU_COMMAND        0x0030u
#define MALI_GPU_STATUS         0x0034u
#define MALI_SHADER_PRESENT_LO  0x0100u
#define MALI_SHADER_PRESENT_HI  0x0104u
#define MALI_L2_PRESENT_LO      0x0120u
#define MALI_SHADER_READY_LO    0x0140u
#define MALI_L2_READY_LO        0x0160u
#define MALI_MCU_CONTROL        0x0700u
#define MALI_MCU_STATUS         0x0704u

/* Mali CSF MCU_STATUS values */
#define MALI_MCU_STATUS_DISABLED 0u
#define MALI_MCU_STATUS_ENABLED  1u
#define MALI_MCU_STATUS_HALT     2u
#define MALI_MCU_STATUS_FATAL    3u

/* Mali Valhall v10+ architecture major >= 10 (Mali-G615 is arch major 11) */
#define MALI_ARCH_MAJOR(gpu_id) (((gpu_id) >> 28) & 0xfu)
#define MALI_ARCH_MINOR(gpu_id) (((gpu_id) >> 24) & 0xfu)
#define MALI_PRODUCT_ID(gpu_id) (((gpu_id) >> 16) & 0xffffu)

struct mt6897_mali_info {
    uint32_t gpu_id;
    uint8_t  arch_major;
    uint8_t  arch_minor;
    uint32_t shader_present_lo;
    uint32_t shader_ready_lo;
    uint32_t l2_present_lo;
    uint32_t l2_ready_lo;
    uint32_t mcu_status;
    uint8_t  shader_core_count;
};

/* Read-only assessment of a previously collected snapshot.
 * READY means the observed blocks report ready; it does not imply that
 * firmware loading, queues, MMU mappings or rendering have been validated.
 */
enum mt6897_mali_readiness {
    MT6897_MALI_UNAVAILABLE = 0,
    MT6897_MALI_INCONSISTENT,
    MT6897_MALI_WAITING,
    MT6897_MALI_MCU_FAULT,
    MT6897_MALI_BLOCKS_READY
};

enum mt6897_mali_readiness mt6897_mali_csf_assess(
    const struct mt6897_mali_info *info);

int mt6897_mali_csf_probe(uintptr_t gpu_base, struct mt6897_mali_info *out);
int mt6897_mali_csf_is_valhall_csf(uint32_t gpu_id);

#endif /* MT6897_MALI_CSF_H */
