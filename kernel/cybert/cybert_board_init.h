/*
 * cybert_board_init.h — Unified XNU/Darwin board bring-up orchestrator
 * for Motorola Edge 60 Pro (cybert, MT6897).
 *
 * Orchestrates all verified MT6897/cybert drivers in safe bring-up order:
 *   1. TOPRGU watchdog (30 s auto-return safety net)
 *   2. ARM GICv3 distributor + CPU 0 redistributor
 *   3. ARMv8 Generic Timer frequency check
 *   4. LVTS thermal guard (aborts if SoC >= 95 C)
 *   5. DISP_OVL0 live framebuffer discovery
 *   6. SPMI PMIC (MT6363 SID 4 / MT6368 SID 5) + MT6685 RTC
 *   7. Read-only UFSHCI probe
 *   8. Mali-G615 MC6 read-only GPU ID probe
 *
 * Cross-compiled for AArch64 and integration-tested in CI;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef CYBERT_BOARD_INIT_H
#define CYBERT_BOARD_INIT_H

#include <stdint.h>

#define CYBERT_INIT_WDOG_OK     (1u << 0)
#define CYBERT_INIT_GIC_OK      (1u << 1)
#define CYBERT_INIT_TIMER_OK    (1u << 2)
#define CYBERT_INIT_THERMAL_OK  (1u << 3)
#define CYBERT_INIT_OVL_OK      (1u << 4)
#define CYBERT_INIT_PMIC_OK     (1u << 5)
#define CYBERT_INIT_UFS_RO_OK   (1u << 6)
#define CYBERT_INIT_GPU_PROBE   (1u << 7)

/* Independent observations, never permission to submit work or flip buffers. */
#define CYBERT_GRAPHICS_FB_LAYOUT  (1u << 0)
#define CYBERT_GRAPHICS_MCU_ON     (1u << 1)
#define CYBERT_GRAPHICS_SHADERS_ON (1u << 2)
#define CYBERT_GRAPHICS_L2_ON      (1u << 3)
#define CYBERT_GRAPHICS_BAD_MASK   (1u << 4)
#define CYBERT_GRAPHICS_BLOCKS_READY (1u << 5)
#define CYBERT_GRAPHICS_MCU_FAULT    (1u << 6)

struct cybert_board_state {
    uint32_t init_mask;
    uint32_t gic_max_irqs;
    uint64_t timer_hz;
    int32_t  soc_temp_mc;
    uint64_t fb_device_addr; /* raw OVL address, not CPU PA or proven IOVA */
    uint32_t fb_w;
    uint32_t fb_h;
    uint16_t pmic_main_id;
    uint16_t pmic_sec_id;
    uint32_t ufs_version;
    uint8_t  gpu_shader_cores;
    uint32_t gpu_id;
    uint32_t gpu_shader_present;
    uint32_t gpu_shader_ready;
    uint32_t gpu_mcu_status;
    uint32_t gpu_l2_present, gpu_l2_ready;
    uint32_t fb_stride_bytes;
    uint64_t fb_span_bytes;
    uint32_t graphics_flags;
};

/*
 * Run early board bring-up. Returns 0 if mandatory core subsystems
 * (watchdog, GICv3, timer, thermal safe) succeeded; -1 on fatal/overtemp.
 */
int cybert_board_early_init(struct cybert_board_state *st);

#endif /* CYBERT_BOARD_INIT_H */
