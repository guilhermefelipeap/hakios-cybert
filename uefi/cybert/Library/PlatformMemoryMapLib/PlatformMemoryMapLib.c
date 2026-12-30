/*
 * PlatformMemoryMapLib.c — Static physical memory map descriptor table for
 * Mu-Silicium UEFI on Motorola Edge 60 Pro (cybert, MT6897).
 *
 * Self-contained C table so it can be both compiled into Mu-Silicium EDK2
 * AND validated by host unit tests (4 KiB alignment, non-overlapping regions).
 */
#include <stdint.h>
#include <stddef.h>
#include "../../Include/CybertMemoryMap.h"

enum cybert_mem_attr {
    CYBERT_MEM_DEVICE = 0,
    CYBERT_MEM_WRITE_BACK = 1,
    CYBERT_MEM_WRITE_COMBINE = 2,
};

struct cybert_mem_region {
    const char          *name;
    uint64_t             phys_base;
    uint64_t             length;
    enum cybert_mem_attr attr;
};

static const struct cybert_mem_region g_cybert_mem_map[] = {
    /* Primary SoC I/O window (GICv3, GPIO, LVTS, UFS, USB, Mali, OVL, TOPRGU, SPMI) */
    { "MT6897_SOC_IO",   CYBERT_SOC_IO_BASE,    CYBERT_SOC_IO_SIZE,  CYBERT_MEM_DEVICE },

    /* Early stage-1 loader & UEFI FD (safe below 0x47c80000 LK DTB) */
    { "STAGE1_LOADER",   0x40000000ULL,         0x02000000ULL,       CYBERT_MEM_WRITE_BACK },
    { "UEFI_FD",         0x42000000ULL,         0x00300000ULL,       CYBERT_MEM_WRITE_BACK },
    { "UEFI_STACK_HEAP", 0x42300000ULL,         0x05900000ULL,       CYBERT_MEM_WRITE_BACK },

    /* LK DTB container region (0x47c80000, ~400 KiB -> reserve 2 MiB) */
    { "LK_DTB_RESERVED", 0x47C00000ULL,         0x00200000ULL,       CYBERT_MEM_WRITE_BACK },

    /* Live ramoops/pstore region confirmed on physical cybert (/proc/cmdline 2026-12-30) */
    { "RAMOOPS_PSTORE",  CYBERT_RAMOOPS_PA,     CYBERT_RAMOOPS_SIZE, CYBERT_MEM_WRITE_BACK },

    /* Main OS DRAM below active LK framebuffer (0x48200000 .. 0xfd91f000) */
    { "OS_DRAM_LOW",     0x48200000ULL,         0xB571F000ULL,       CYBERT_MEM_WRITE_BACK },

    /* Active LK framebuffer confirmed on physical cybert (fbdiag 2026-12-30) */
    { "LK_FRAMEBUFFER",  CYBERT_FB_PA,          CYBERT_FB_SIZE,      CYBERT_MEM_WRITE_COMBINE },

    /* Upper 9 GiB DRAM bank (12 GiB total: 0x40000000 .. 0x3_4000_0000) */
    { "OS_DRAM_HIGH",    0x100000000ULL,        0x240000000ULL,      CYBERT_MEM_WRITE_BACK },
};

const struct cybert_mem_region *cybert_get_memory_map(size_t *out_count)
{
    if (out_count)
        *out_count = sizeof(g_cybert_mem_map) / sizeof(g_cybert_mem_map[0]);
    return g_cybert_mem_map;
}

int cybert_validate_memory_map(void)
{
    size_t n = 0;
    const struct cybert_mem_region *m = cybert_get_memory_map(&n);
    if (!m || n == 0)
        return -1;

    for (size_t i = 0; i < n; i++) {
        if (m[i].length == 0ULL)
            return -1;
        /* Every region must be 4 KiB page aligned */
        if ((m[i].phys_base & 0xfffULL) != 0ULL || (m[i].length & 0xfffULL) != 0ULL)
            return -1;
        uint64_t end_i = m[i].phys_base + m[i].length;
        if (end_i < m[i].phys_base)
            return -1;
        for (size_t j = i + 1; j < n; j++) {
            uint64_t end_j = m[j].phys_base + m[j].length;
            if (m[i].phys_base < end_j && m[j].phys_base < end_i)
                return -1; /* overlap detected */
        }
    }
    return 0;
}
