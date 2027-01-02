/*
 * End-to-end integration test for kernel/cybert/cybert_board_init.c
 * and uefi/cybert/Library/PlatformMemoryMapLib/PlatformMemoryMapLib.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../cybert_board_init.h"
#include "../../../drivers/mt6897_mmio.h"
#include "../../../drivers/mt6897_toprgu.h"
#include "../../../drivers/mt6897_gicv3.h"
#include "../../../drivers/mt6897_lvts.h"
#include "../../../drivers/mt6897_ovl.h"
#include "../../../drivers/mt6897_pmic_mmio.h"
#include "../../../drivers/mt6897_ufshci_ro.h"
#include "../../../drivers/mt6897_mali_csf.h"

extern int cybert_validate_memory_map(void);

static uint32_t pitch = 0x10000u | 4992u;
static uint32_t gpu_id = 0xb8a20000u, ready = 3u, l2_ready = 1u;
static uint32_t mcu_status = MALI_MCU_STATUS_ENABLED;
static uint32_t g_spmi_sta = PMIF_SWINF_FSM_IDLE;
static uint32_t g_spmi_rdata;
static uint32_t g_lvts_msr0 = LVTS_MSR_VALID_BIT | 50000u; /* 50 C */

uint64_t mt6897_timer_mock_freq(void)  { return 13000000ULL; }
uint64_t mt6897_timer_mock_ticks(void) { return 13000000ULL; }

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    const struct mt6897_spmi_layout *spmi = &mt6897_spmi_default_layout;
    const struct mt6897_ovl_layout  *ovl  = &mt6897_ovl0_default_layout;

    if (addr == MT6897_GICD_BASE + GICD_TYPER) return 0x0fu;
    if (addr == MT6897_GICD_BASE + GICD_CTLR)  return 0u;
    if (addr == MT6897_GICR_BASE + GICR_WAKER) return 0u;
    if (addr == MT6897_LVTS_BASE + LVTS_MSR0_OFF) return g_lvts_msr0;
    if (addr == ovl->base + ovl->l0_addr)    return 0x7e000000u;
    if (addr == ovl->base + ovl->l0_addr_msb) return 0u;
    if (addr == ovl->base + ovl->l0_pitch) return pitch;
    if (addr == ovl->base + ovl->l0_srcsize) return (CYBERT_PANEL_HEIGHT << 16) | CYBERT_PANEL_WIDTH;
    if (addr == spmi->base + spmi->swinf_sta)   return g_spmi_sta;
    if (addr == spmi->base + spmi->swinf_rdata) return g_spmi_rdata;
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_CAP) return 0x0107001fu;
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_VER) return 0x00000400u;
    if (addr == MT6897_UFSHCI_BASE + UFSHCI_REG_HCS) return UFSHCI_HCS_DP | UFSHCI_HCS_UCRDY;
    if (addr == MT6897_MALI_GPU_BASE + MALI_GPU_ID) return gpu_id;
    if (addr == MT6897_MALI_GPU_BASE + MALI_SHADER_READY_LO) return ready;
    if (addr == MT6897_MALI_GPU_BASE + MALI_L2_PRESENT_LO) return 1u;
    if (addr == MT6897_MALI_GPU_BASE + MALI_L2_READY_LO) return l2_ready;
    if (addr == MT6897_MALI_GPU_BASE + MALI_MCU_STATUS) return mcu_status;
    if (addr == MT6897_MALI_GPU_BASE + MALI_SHADER_PRESENT_LO) return 0x3fu;
    return 0u;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    const struct mt6897_spmi_layout *spmi = &mt6897_spmi_default_layout;
    if (addr == spmi->base + spmi->swinf_acc) {
        uint8_t sid = (uint8_t)((val >> 24) & 0xfu);
        uint16_t reg = (uint16_t)(val & 0xffffu);
        if (sid == MT6363_SPMI_SID)
            g_spmi_rdata = (reg == MT636X_REG_SWCID_L) ? 0x63u : 0x63u;
        else if (sid == MT6368_SPMI_SID)
            g_spmi_rdata = (reg == MT636X_REG_SWCID_L) ? 0x68u : 0x63u;
        g_spmi_sta = PMIF_SWINF_FSM_WFVLDCLR | PMIF_SWINF_VLD_BIT;
    } else if (addr == spmi->base + spmi->swinf_vld_clr) {
        g_spmi_sta = PMIF_SWINF_FSM_IDLE;
    }
}

int main(void)
{
    /* 1. Validate Mu-Silicium UEFI memory map (4 KiB aligned, zero overlaps) */
    assert(cybert_validate_memory_map() == 0);

    /* 2. Run full cybert XNU board early-init sequence */
    struct cybert_board_state st;
    assert(cybert_board_early_init(&st) == 0);
    assert(st.init_mask == 0xffu); /* all 8 subsystems initialized cleanly */
    assert(st.gic_max_irqs == 512u);
    assert(st.timer_hz == 13000000ULL);
    assert(st.soc_temp_mc == 50000);
    assert(st.fb_device_addr == 0x7e000000ULL && st.fb_w == 1220u && st.fb_h == 2712u);
    assert(st.pmic_main_id == 0x6363u && st.pmic_sec_id == 0x6368u);
    assert(st.ufs_version == 0x00000400u);
    assert(st.gpu_shader_cores == 6u);
    assert(st.gpu_id == 0xb8a20000 && st.gpu_shader_present == 0x3f);
    assert(st.gpu_shader_ready == 3 && st.gpu_mcu_status == MALI_MCU_STATUS_ENABLED);

    assert(st.fb_stride_bytes == 4992 && st.fb_span_bytes == 4992ull * 2712);
    const unsigned gpu_flags = CYBERT_GRAPHICS_MCU_ON | CYBERT_GRAPHICS_SHADERS_ON |
                               CYBERT_GRAPHICS_L2_ON;
    assert(st.graphics_flags == (CYBERT_GRAPHICS_FB_LAYOUT | gpu_flags));
    gpu_id = 0;
    assert(!cybert_board_early_init(&st));
    assert(st.graphics_flags == CYBERT_GRAPHICS_FB_LAYOUT);
    assert(!(st.init_mask & CYBERT_INIT_GPU_PROBE) && !st.gpu_id);
    gpu_id = 0xb8a20000u;
    pitch = 4876;
    assert(!cybert_board_early_init(&st));
    assert(st.graphics_flags == gpu_flags && !st.fb_span_bytes);
    pitch = 4992;
    ready = 0x40;
    assert(!cybert_board_early_init(&st));
    assert(st.graphics_flags & CYBERT_GRAPHICS_BAD_MASK);
    assert(!(st.graphics_flags & CYBERT_GRAPHICS_SHADERS_ON));
    ready = 3;
    l2_ready = 2;
    assert(!cybert_board_early_init(&st));
    assert(st.graphics_flags & CYBERT_GRAPHICS_BAD_MASK);
    assert(!(st.graphics_flags & CYBERT_GRAPHICS_L2_ON));

    ready = 0x3f;
    l2_ready = 1;
    assert(!cybert_board_early_init(&st));
    assert(st.graphics_flags & CYBERT_GRAPHICS_BLOCKS_READY);
    mcu_status = MALI_MCU_STATUS_FATAL;
    assert(!cybert_board_early_init(&st));
    assert(st.graphics_flags & CYBERT_GRAPHICS_MCU_FAULT);
    assert(!(st.graphics_flags & CYBERT_GRAPHICS_BLOCKS_READY));

    /* 3. Verify thermal safety abort (>= 95 C) stops bring-up cleanly */
    g_lvts_msr0 = LVTS_MSR_VALID_BIT | 49100u; /* ~105 C */
    assert(cybert_board_early_init(&st) == -1);

    printf("cybert UEFI memory map + XNU board early-init integration OK\n");
    return 0;
}
