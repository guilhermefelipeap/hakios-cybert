/*
 * handoff.h — Binary handoff structure from MT6897 stage-1 loader
 * to UEFI (Mu-Silicium / DarwinBoot) or Phase 2/3 diagnostics.
 *
 * All addresses are physical (PA). Off-device contract only.
 */
#ifndef CYBERT_MT6897_HANDOFF_H
#define CYBERT_MT6897_HANDOFF_H

#include <stdint.h>

#define CYBERT_HANDOFF_MAGIC   0x43594231u /* "CYB1" */
#define CYBERT_HANDOFF_VERSION 1u

/* Known cybert MT6897 boot constants (vendor_boot.img v4 + soc.dtsi) */
#define CYBERT_KERNEL_LOAD_PA  0x40000000ULL
#define CYBERT_DTB_LOAD_PA     0x47c80000ULL
#define CYBERT_RAMDISK_LOAD_PA 0x66f00000ULL
#define CYBERT_BOOT_A_MAX_SIZE (64ULL * 1024ULL * 1024ULL)

struct cybert_handoff_fb {
    uint64_t phys_base;
    uint64_t size;
    uint32_t width;
    uint32_t height;
    uint32_t stride_bytes;
    uint32_t pixel_format; /* 0 = unknown, 1 = XRGB8888, 2 = BGRA8888 */
};

struct cybert_handoff {
    uint32_t magic;
    uint32_t version;
    uint32_t entry_el;
    uint32_t flags;
    uint64_t fdt_pa;
    uint32_t fdt_size;
    uint32_t reserved0;
    uint64_t dram_base;
    uint64_t dram_size;
    uint64_t pstore_pa;
    uint64_t pstore_size;
    uint64_t uefi_fd_pa;
    uint64_t uefi_fd_size;
    struct cybert_handoff_fb fb;
};

#endif /* CYBERT_MT6897_HANDOFF_H */
