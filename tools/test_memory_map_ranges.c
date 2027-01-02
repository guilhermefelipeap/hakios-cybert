/* Portable host test for the pure memory-map builder. */
#include <assert.h>
#include <stdio.h>
#include "../loader/mt6897/memory_map.h"

static void check_overlaps(void)
{
    efi_memory_descriptor map[CYBERT_MAP_MAX];
    uint32_t seed = 12345;
    for (unsigned trial = 0; trial < 200; ++trial) {
        struct fdt_reservations r = {0};
        r.count = 8;
        for (unsigned i = 0; i < r.count; ++i) {
            seed = seed * 1664525u + 1013904223u;
            r.ranges[i].start = 0xa0000000ULL + ((seed >> 16) % 32) * 4096ULL;
            r.ranges[i].end = r.ranges[i].start + (1 + (seed >> 28)) * 4096ULL;
        }
        int n = cybert_map(map, 0x40000000, 12ULL << 30, 0x90000000,
                           0xa0000000, 32 * 4096, 0, 0,
                           (struct cybert_range){0x100000000, 0x110000000}, &r);
        assert(n > 0);
        uint64_t cursor = 0x40000000;
        for (int i = 0; i < n; ++i) {
            assert(map[i].phys_start == cursor && map[i].pages);
            cursor += map[i].pages << 12;
        }
        assert(cursor == 0x340000000ULL);
        for (unsigned page = 0; page < 48; ++page) {
            uint64_t p = 0xa0000000ULL + page * 4096ULL;
            int reserved = 0, found = 0;
            for (unsigned i = 0; i < r.count; ++i)
                reserved |= p >= r.ranges[i].start && p < r.ranges[i].end;
            for (int i = 0; i < n; ++i) {
                uint64_t start = map[i].phys_start;
                if (p >= start && p - start < (map[i].pages << 12)) {
                    assert(map[i].type == (reserved || page < 32 ? EFI_RESERVED_MEM : EFI_CONVENTIONAL_MEM));
                    assert(map[i].attribute == (!reserved && page < 32 ? EFI_MEMORY_WC : EFI_MEMORY_WB));
                    ++found;
                }
            }
            assert(found == 1);
        }
    }
}

static void check_pool_holes(void)
{
    efi_memory_descriptor map[CYBERT_MAP_MAX];
    const uint64_t base = 0x52000000, limit = base + 48 * 4096;
    const struct cybert_range pool = {base, limit};
    struct fdt_reservations r = {.count = 22};
    /* Synthetic geometry, not a claim about actual usable phone RAM. */
    for (unsigned i = 0; i < r.count; ++i) {
        r.ranges[i].start = base + (2*i+1)*4096;
        r.ranges[i].end = r.ranges[i].start + 4096;
    }
    unsigned n = cybert_map(map, 0x40000000, 12ULL << 30, limit,
                           0, 0, 0, 0, (struct cybert_range){0,0}, &r);
    assert(n);
    uint64_t p = UINT64_MAX;
    /* First contiguous two-page run is after the last reserved page. */
    assert(cybert_pool_find(map, n, pool, base, 8192, UINT64_MAX, &p));
    assert(p == base + 44*4096);
    p = UINT64_MAX;
    assert(!cybert_pool_find(map, n, pool, base, 8192, base+45*4096-1, &p));
    assert(p == UINT64_MAX);
    assert(cybert_pool_find(map, n, pool, base, 8192, base+46*4096-1, &p));
    assert(p == base+44*4096);
    uint64_t cursor = base;
    for (unsigned i = 0; i < 48; ++i) {
        if (i < 44 && (i & 1))
            continue;
        assert(cybert_pool_find(map, n, pool, cursor, 4096, UINT64_MAX, &p));
        assert(p == base + i*4096);
        cursor = p+4096;
    }
    assert(!cybert_pool_find(map, n, pool, cursor, 4096, UINT64_MAX, &p));
    assert(!cybert_pool_find(map, n, pool, base+1, 4096, UINT64_MAX, &p));
    assert(!cybert_pool_find(map, n, pool, base, UINT64_MAX, UINT64_MAX, &p));
    /* A rejected map must not produce an allocation, even with free pages. */
    r.incomplete = 1;
    n = cybert_map(map, 0x40000000, 12ULL << 30, limit,
                   0, 0, 0, 0, (struct cybert_range){0,0}, &r);
    assert(!n && !cybert_pool_find(map, n, pool, base, 4096, UINT64_MAX, &p));
    /* Invalid descriptors after an otherwise usable entry fail closed. */
    efi_memory_descriptor bad[] = {
        {EFI_LOADER_DATA, 0, base, base, 2, EFI_MEMORY_WB},
        {EFI_LOADER_DATA, 0, base+4096, base+4096, 1, EFI_MEMORY_WB}
    };
    p = UINT64_MAX;
    assert(!cybert_pool_find(bad, 2, pool, base, 4096, UINT64_MAX, &p));
    assert(p == UINT64_MAX);
}

int main(void)
{
    efi_memory_descriptor map[CYBERT_MAP_MAX];
    struct fdt_reservations reserved = {
        .count = 2,
        .ranges = {{0xa0001000, 0xa0002000}, {0xa0002000, 0xa0004000}}
    };
    int n = cybert_map(map, 0x40000000, 12ULL << 30, 0x90000000,
                       0xa0000000, 0x3000, 0, 0,
                       (struct cybert_range){0x100000000, 0x110000000}, &reserved);
    assert(n > 0);
    uint64_t cursor = 0x40000000;
    unsigned seen_fb = 0, seen_reserved = 0;
    for (int i = 0; i < n; ++i) {
        assert(map[i].phys_start == cursor && map[i].pages);
        if (cursor == 0xa0000000) {
            assert(map[i].type == EFI_RESERVED_MEM && map[i].attribute == EFI_MEMORY_WC);
            ++seen_fb;
        }
        if (cursor == 0xa0001000 || cursor == 0xa0002000) {
            assert(map[i].type == EFI_RESERVED_MEM && map[i].attribute == EFI_MEMORY_WB);
            ++seen_reserved;
        }
        cursor += map[i].pages << 12;
    }
    assert(cursor == 0x340000000ULL && seen_fb == 1 && seen_reserved == 2);
    assert(!cybert_map(NULL, 0x40000000, 4096, 0x40000000, 0, 0, 0, 0,
                       (struct cybert_range){0, 0}, NULL));
    reserved.incomplete = 1;
    assert(!cybert_map(map, 0x40000000, 12ULL << 30, 0x90000000, 0, 0, 0, 0,
                       (struct cybert_range){0, 0}, &reserved));
    check_overlaps();
    check_pool_holes();
    puts("Memory map ranges OK");
    return 0;
}
