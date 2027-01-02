/*
 * Host mock-MMIO unit tests for mt6897_mali_csf.c (Mali-G615 MC6, Valhall v11).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_mali_csf.h"
#include "../mt6897_mmio.h"

/* Valhall v11 (arch_major=11, arch_minor=8, Mali-G615 MC6 -> 6 shader cores) */
static unsigned writes;
static uint32_t g_gpu_id = 0xb8a20000u;
static uint32_t g_shader_present = 0x0000003fu; /* 6 cores */
static uint32_t g_shader_ready   = 0x0000003fu;
static uint32_t g_l2_present     = 0x00000001u;
static uint32_t g_l2_ready       = 0x00000001u;
static uint32_t g_mcu_status     = MALI_MCU_STATUS_ENABLED;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MT6897_MALI_GPU_BASE + MALI_GPU_ID)            return g_gpu_id;
    if (addr == MT6897_MALI_GPU_BASE + MALI_SHADER_PRESENT_LO) return g_shader_present;
    if (addr == MT6897_MALI_GPU_BASE + MALI_SHADER_READY_LO)   return g_shader_ready;
    if (addr == MT6897_MALI_GPU_BASE + MALI_L2_PRESENT_LO)     return g_l2_present;
    if (addr == MT6897_MALI_GPU_BASE + MALI_L2_READY_LO)       return g_l2_ready;
    if (addr == MT6897_MALI_GPU_BASE + MALI_MCU_STATUS)        return g_mcu_status;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val) { (void)addr; (void)val; ++writes; }

int main(void)
{
    struct mt6897_mali_info info;

    assert(mt6897_mali_csf_probe(0, &info) == -1);
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == 0);
    assert(info.arch_major == 11u);
    assert(info.arch_minor == 8u);
    assert(info.shader_core_count == 6u);
    assert(info.mcu_status == MALI_MCU_STATUS_ENABLED);

    assert(mt6897_mali_csf_assess(&info) == MT6897_MALI_BLOCKS_READY);
    assert(mt6897_mali_csf_assess(0) == MT6897_MALI_UNAVAILABLE);
    g_shader_ready = 0x1fu;
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == 0);
    assert(mt6897_mali_csf_assess(&info) == MT6897_MALI_WAITING);
    g_shader_ready = 0x7fu;
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == 0);
    assert(mt6897_mali_csf_assess(&info) == MT6897_MALI_INCONSISTENT);
    g_shader_ready = 0x3fu;
    g_mcu_status = MALI_MCU_STATUS_FATAL;
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == 0);
    assert(mt6897_mali_csf_assess(&info) == MT6897_MALI_MCU_FAULT);
    g_mcu_status = MALI_MCU_STATUS_DISABLED;
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == 0);
    assert(mt6897_mali_csf_assess(&info) == MT6897_MALI_WAITING);
    assert(writes == 0u);

    /* Reject Bifrost v6 (Mali-G72, arch_major=6) and dead bus */
    g_gpu_id = 0x62210000u;
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == -1);
    g_gpu_id = 0xffffffffu;
    assert(mt6897_mali_csf_probe(MT6897_MALI_GPU_BASE, &info) == -1);

    printf("mt6897_mali_csf (Mali-G615 MC6) MMIO mock tests OK\n");
    return 0;
}
