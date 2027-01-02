/*
 * cybert_board_init.c — Unified XNU/Darwin board bring-up orchestrator
 * for Motorola Edge 60 Pro (cybert, MT6897).
 */
#include "cybert_board_init.h"
#include "../../drivers/mt6897_toprgu.h"
#include "../../drivers/mt6897_gicv3.h"
#include "../../drivers/mt6897_timer.h"
#include "../../drivers/mt6897_lvts.h"
#include "../../drivers/mt6897_ovl.h"
#include "../../drivers/mt6897_pmic_mmio.h"
#include "../../drivers/mt6897_ufshci_ro.h"
#include "../../drivers/mt6897_mali_csf.h"

int cybert_board_early_init(struct cybert_board_state *st)
{
    if (!st)
        return -1;

    uint8_t *z = (uint8_t *)st;
    for (unsigned i = 0; i < sizeof(*st); i++)
        z[i] = 0;

    /* 1. Arm 30-second auto-return watchdog first (iron safety rule) */
    if (mt6897_toprgu_arm(MT6897_TOPRGU_BASE, 30u) != 0)
        return -1;
    st->init_mask |= CYBERT_INIT_WDOG_OK;

    /* 2. Initialize ARM GICv3 distributor and CPU 0 redistributor */
    struct mt6897_gicv3_info ginfo;
    if (mt6897_gicd_init(MT6897_GICD_BASE, 10000u, &ginfo) != 0 ||
        mt6897_gicr_wake_cpu(MT6897_GICR_BASE, 0u, 10000u) != 0) {
        return -1;
    }
    st->gic_max_irqs = ginfo.max_irqs;
    st->init_mask |= CYBERT_INIT_GIC_OK;

    /* 3. Verify ARMv8 Generic Timer frequency */
    st->timer_hz = mt6897_timer_freq_hz();
    if (st->timer_hz == 0ULL)
        return -1;
    st->init_mask |= CYBERT_INIT_TIMER_OK;

    /* 4. Check LVTS thermal guard (abort if >= 95 C) */
    if (mt6897_lvts_max_temp_mc(MT6897_LVTS_BASE, &mt6897_lvts_default_cal,
                                &st->soc_temp_mc) == 0) {
        if (st->soc_temp_mc >= CYBERT_THERMAL_TRIP_MC)
            return -1;
        st->init_mask |= CYBERT_INIT_THERMAL_OK;
    }

    /* 5. Non-fatal peripheral probes: OVL0 framebuffer */
    uint64_t device_addr = mt6897_ovl_read_fb_addr(&mt6897_ovl0_default_layout);
    uint32_t w = 0, h = 0;
    if (device_addr != 0ULL &&
        mt6897_ovl_read_l0_size(&mt6897_ovl0_default_layout, &w, &h) == 0) {
        st->fb_device_addr = device_addr;
        st->fb_w = w;
        st->fb_h = h;
        st->fb_stride_bytes = mt6897_ovl_read_l0_pitch(&mt6897_ovl0_default_layout);
        /* Model the portrait XRGB8888 surface, including padding in each row. */
        uint64_t span = (uint64_t)st->fb_stride_bytes * h;
        if (w == CYBERT_PANEL_WIDTH && h == CYBERT_PANEL_HEIGHT &&
            !(device_addr & 63u) && !(st->fb_stride_bytes & 3u) &&
            st->fb_stride_bytes >= w * 4u && device_addr <= (1ULL << 36) - span) {
            st->fb_span_bytes = span;
            st->graphics_flags |= CYBERT_GRAPHICS_FB_LAYOUT;
        }
        st->init_mask |= CYBERT_INIT_OVL_OK;
    }

    /* 6. SPMI PMICs (MT6363 SID 4 + MT6368 SID 5) */
    if (mt6897_pmic_read_chip_id(&mt6897_spmi_default_layout,
                                 MT6363_SPMI_SID, &st->pmic_main_id) == 0 &&
        mt6897_pmic_read_chip_id(&mt6897_spmi_default_layout,
                                 MT6368_SPMI_SID, &st->pmic_sec_id) == 0) {
        st->init_mask |= CYBERT_INIT_PMIC_OK;
    }

    /* 7. Read-only UFSHCI probe */
    struct mt6897_ufshci_info uinfo;
    if (mt6897_ufshci_probe_ro(MT6897_UFSHCI_BASE, &uinfo) == 0) {
        st->ufs_version = uinfo.version;
        st->init_mask |= CYBERT_INIT_UFS_RO_OK;
    }

    /* 8. Read-only Mali-G615 CSF GPU probe */
    struct mt6897_mali_info minfo;
    if (mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &minfo) == 0) {
        st->gpu_shader_cores = minfo.shader_core_count;
        st->gpu_id = minfo.gpu_id;
        st->gpu_shader_present = minfo.shader_present_lo;
        st->gpu_shader_ready = minfo.shader_ready_lo;
        st->gpu_mcu_status = minfo.mcu_status;
        st->gpu_l2_present = minfo.l2_present_lo;
        st->gpu_l2_ready = minfo.l2_ready_lo;
        if (minfo.mcu_status == MALI_MCU_STATUS_ENABLED)
            st->graphics_flags |= CYBERT_GRAPHICS_MCU_ON;
        if ((minfo.shader_ready_lo & ~minfo.shader_present_lo) ||
            (minfo.l2_ready_lo & ~minfo.l2_present_lo)) {
            st->graphics_flags |= CYBERT_GRAPHICS_BAD_MASK;
        } else {
            if (minfo.shader_ready_lo)
                st->graphics_flags |= CYBERT_GRAPHICS_SHADERS_ON;
            if (minfo.l2_ready_lo)
                st->graphics_flags |= CYBERT_GRAPHICS_L2_ON;
        }
        enum mt6897_mali_readiness state = mt6897_mali_csf_assess(&minfo);
        if (state == MT6897_MALI_BLOCKS_READY)
            st->graphics_flags |= CYBERT_GRAPHICS_BLOCKS_READY;
        if (state == MT6897_MALI_MCU_FAULT)
            st->graphics_flags |= CYBERT_GRAPHICS_MCU_FAULT;
        st->init_mask |= CYBERT_INIT_GPU_PROBE;
    }

    mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
    return 0;
}
