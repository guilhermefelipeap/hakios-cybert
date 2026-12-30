/*
 * mt6897_mali_csf.c — ARM Mali-G615 MC6 (Valhall v11, CSF) probe driver.
 */
#include "mt6897_mali_csf.h"
#include "mt6897_mmio.h"

static uint8_t popcount32(uint32_t v)
{
    uint8_t c = 0;
    while (v) {
        c = (uint8_t)(c + (v & 1u));
        v >>= 1;
    }
    return c;
}

int mt6897_mali_csf_is_valhall_csf(uint32_t gpu_id)
{
    if (gpu_id == 0u || gpu_id == 0xffffffffu)
        return 0;
    return MALI_ARCH_MAJOR(gpu_id) >= 10u ? 1 : 0;
}

int mt6897_mali_csf_probe(uintptr_t gpu_base, struct mt6897_mali_info *out)
{
    if (gpu_base == 0 || !out)
        return -1;

    uint32_t id = mt6897_mmio_read32(gpu_base + MALI_GPU_ID);
    if (!mt6897_mali_csf_is_valhall_csf(id))
        return -1;

    out->gpu_id = id;
    out->arch_major = (uint8_t)MALI_ARCH_MAJOR(id);
    out->arch_minor = (uint8_t)MALI_ARCH_MINOR(id);
    out->shader_present_lo = mt6897_mmio_read32(gpu_base + MALI_SHADER_PRESENT_LO);
    out->shader_ready_lo   = mt6897_mmio_read32(gpu_base + MALI_SHADER_READY_LO);
    out->l2_present_lo     = mt6897_mmio_read32(gpu_base + MALI_L2_PRESENT_LO);
    out->l2_ready_lo       = mt6897_mmio_read32(gpu_base + MALI_L2_READY_LO);
    out->mcu_status        = mt6897_mmio_read32(gpu_base + MALI_MCU_STATUS) & 0x3u;
    out->shader_core_count = popcount32(out->shader_present_lo);
    return 0;
}
