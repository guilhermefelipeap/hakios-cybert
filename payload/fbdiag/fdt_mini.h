/*
 * fdt_mini.h — Minimal freestanding Flattened Device Tree (FDT) reader.
 * Used by fbdiag to inspect the live FDT passed by LK (or QEMU) in x0:
 *   - /chosen bootargs
 *   - /memory reg (first bank base/size)
 *   - /reserved-memory ramoops / pstore / mrdump region
 *   - simple-framebuffer (reg, width, height, stride)
 */
#ifndef FDT_MINI_H
#define FDT_MINI_H

#include <stdint.h>
#include <stddef.h>

#define FDT_MAGIC 0xd00dfeedU

struct fdt_fb_info {
    uint64_t base;
    uint64_t size;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t found;
};

struct fdt_mem_region {
    uint64_t base;
    uint64_t size;
    uint32_t found;
};

struct fdt_summary {
    uint32_t valid;
    uint32_t totalsize;
    uint32_t version;
    struct fdt_mem_region memory;
    struct fdt_mem_region pstore;
    struct fdt_fb_info fb;
    char bootargs[256];
};

/* Parse an FDT blob in memory. Returns 0 on valid FDT, -1 otherwise. */
int fdt_mini_parse(const void *fdt, struct fdt_summary *out);

#endif
