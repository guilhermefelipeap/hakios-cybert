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

#define FDT_MAX_RESERVED 64u
struct fdt_reservations {
    uint32_t count;
    uint32_t incomplete;
    struct { uint64_t start, end; } ranges[FDT_MAX_RESERVED];
};

struct fdt_summary {
    struct fdt_reservations reserved;
    uint32_t valid;
    uint32_t totalsize;
    uint32_t version;
    struct fdt_mem_region memory;
    struct fdt_mem_region pstore;
    struct fdt_fb_info fb;
    char bootargs[256];
};

/* Check a fixed staging area against the first bank and firmware exclusions. */
static inline int fdt_can_stage(const struct fdt_summary *s, uint64_t pa, uint64_t len)
{
    if (!s->valid || !s->memory.found || !len || s->reserved.incomplete ||
        s->reserved.count > FDT_MAX_RESERVED ||
        s->memory.size > UINT64_MAX - s->memory.base ||
        pa < s->memory.base || len > s->memory.size ||
        pa - s->memory.base > s->memory.size - len)
        return 0;
    if (s->fb.found && (!s->fb.size || s->fb.size > UINT64_MAX - s->fb.base ||
        (pa < s->fb.base + s->fb.size && s->fb.base < pa + len)))
        return 0;
    for (unsigned i = 0; i < s->reserved.count; ++i)
        if (pa < s->reserved.ranges[i].end && s->reserved.ranges[i].start < pa + len)
            return 0;
    return 1;
}

/* Parse an FDT blob in memory. Returns 0 on valid FDT, -1 otherwise. */
int fdt_mini_parse(const void *fdt, struct fdt_summary *out);

#endif
