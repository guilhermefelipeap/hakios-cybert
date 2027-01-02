#ifndef CYBERT_MEMORY_MAP_H
#define CYBERT_MEMORY_MAP_H
#include <stdint.h>
#include "../../payload/fbdiag/fdt_mini.h"

#define EFI_CONVENTIONAL_MEM  7u
#define EFI_LOADER_DATA       2u
#define EFI_RUNTIME_MMIO      11u
#define EFI_RESERVED_MEM      0u
#define EFI_MEMORY_WB         0x0000000000000008ULL
#define EFI_MEMORY_WC         0x0000000000000002ULL
#define EFI_MEMORY_UC         0x0000000000000001ULL

typedef struct {
    uint32_t type;
    uint32_t pad;
    uint64_t phys_start;
    uint64_t virt_start;
    uint64_t pages;
    uint64_t attribute;
} efi_memory_descriptor;

/* Half-open page ranges. One initial reservation and four possible holes
 * (XNUP, framebuffer, pstore and the single XNU window used by choose_window). */
struct cybert_range { uint64_t start, end; };
enum { CYBERT_MAP_MAX = 10 + 2 * FDT_MAX_RESERVED };

static inline int cybert_contains(struct cybert_range r, uint64_t start, uint64_t bytes)
{
    return bytes && start >= r.start && start < r.end && bytes <= r.end - start;
}

/* First fit at or above the bump cursor, wholly in one loader descriptor.
 * Never bridge a hole, rewind the cursor, or approve an incomplete map.
 * max_addr is inclusive (UINT64_MAX for AllocateAnyPages). On failure
 * leave *result unchanged. The caller supplies the map from cybert_map. */
static inline int cybert_pool_find(const efi_memory_descriptor *map, unsigned count,
                                   struct cybert_range pool, uint64_t cursor,
                                   uint64_t bytes, uint64_t max_addr, uint64_t *result)
{
    if (!map || !count || count > CYBERT_MAP_MAX || !result ||
        !bytes || ((pool.start | pool.end | cursor | bytes) & 4095) ||
        pool.start >= pool.end || cursor < pool.start || cursor >= pool.end)
        return 0;
    uint64_t previous_end = 0, candidate = 0;
    int found = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint64_t start = map[i].phys_start;
        if ((start & 4095) || !map[i].pages ||
            map[i].pages > (UINT64_MAX - start) / 4096 || start < previous_end)
            return 0;
        uint64_t end = start + map[i].pages * 4096;
        previous_end = end;
        uint64_t p = start > cursor ? start : cursor;
        if (!found && map[i].type == EFI_LOADER_DATA &&
            cybert_contains((struct cybert_range){start, end}, p, bytes) &&
            cybert_contains(pool, p, bytes) && p <= max_addr && bytes - 1 <= max_addr - p) {
            candidate = p;
            found = 1;
        }
    }
    if (found)
        *result = candidate;
    return found;
}

static inline int cybert_map(efi_memory_descriptor *out, uint64_t base, uint64_t size,
                             uint64_t pool_end, uint64_t fb, uint64_t fb_size,
                             uint64_t pstore, uint64_t pstore_size,
                             struct cybert_range claim, const struct fdt_reservations *reserved)
{
    if (!out || !size || (base | size | pool_end) & 4095 || size > UINT64_MAX - base)
        return 0;
    uint64_t end = base + size;
    uint64_t low = base + (size < 0x18000000ULL ? size : 0x18000000ULL);
    if (low < pool_end)
        low = pool_end;
    struct cybert_range holes[] = {
        {0xf0000000ULL, 0xf4000000ULL}, {0, 0}, claim, {0, 0}
    };
    unsigned extra = reserved ? reserved->count : 0;
    if (extra > FDT_MAX_RESERVED || (reserved && reserved->incomplete))
        return 0;
    if (fb) {
        if (!fb_size)
            fb_size = 0xd00000ULL;
        if (fb_size > UINT64_MAX - 4095 || fb > UINT64_MAX - 4095 - fb_size)
            return 0;
        holes[1].start = fb & ~4095ULL;
        holes[1].end = (fb + fb_size + 4095) & ~4095ULL;
    }
    if (pstore_size) {
        if (pstore_size > UINT64_MAX - 4095 || pstore > UINT64_MAX - 4095 - pstore_size)
            return 0;
        holes[3].start = pstore & ~4095ULL;
        holes[3].end = (pstore + pstore_size + 4095) & ~4095ULL;
    }
    /* Split at the next boundary even if the firmware lists regions out
     * of order, overlapping or only partially inside this DRAM bank. */
    int count = 0;
    for (uint64_t cur = base; cur < end;) {
        uint64_t next = end, attr = EFI_MEMORY_WB;
        uint32_t type = cur < low ? EFI_LOADER_DATA : EFI_CONVENTIONAL_MEM;
        if (low > cur && low < next)
            next = low;
        for (unsigned i = 0; i < 4 + extra; ++i) {
            struct cybert_range r = i < 4 ? holes[i] : (struct cybert_range){
                reserved->ranges[i-4].start, reserved->ranges[i-4].end
            };
            if (r.end < r.start || ((r.start | r.end) & 4095))
                return 0;
            if (r.start > cur && r.start < next)
                next = r.start;
            if (r.end > cur && r.end < next)
                next = r.end;
            if (r.start <= cur && cur < r.end) {
                type = i == 2 ? EFI_LOADER_DATA : EFI_RESERVED_MEM;
                /* Later DT reservations override the framebuffer too.
                 * Never carry its WC attribute into a different region. */
                attr = i == 1 ? EFI_MEMORY_WC : EFI_MEMORY_WB;
            }
        }
        if (count >= CYBERT_MAP_MAX)
            return 0;
        out[count++] = (efi_memory_descriptor){
            type, 0, cur, cur, (next - cur) >> 12, attr
        };
        cur = next;
    }
    return count;
}
#endif
