/* Host-only. LTO removes unreferenced AArch64 and peripheral code. */
#include <assert.h>
#include "../loader/mt6897/uefi_shim.c"

int main(void)
{
    struct cybert_handoff h = {
        .dram_base = 0x40000000, .dram_size = 12ULL << 30,
        .fb = {.phys_base = 0xfd91f000, .size = 0xd00000}
    };
    g_cfg.handoff = &h;
    g_cfg.alloc_base = g_alloc_cur = 0x52000000;
    g_cfg.alloc_limit = 0x90000000;
    uint64_t addr = 0;
    assert(shim_allocate_pages(0, 2, 1, &addr) == EFI_SUCCESS && addr == 0x52000000);
    assert(shim_allocate_pages(1, 2, 1, &addr) == EFI_OUT_OF_RESOURCES);
    assert(shim_allocate_pages(0, 2, UINT64_MAX, &addr) == EFI_INVALID_PARAMETER);
    uint64_t bad[] = {0x58000000, 0x8ffff000, 0xeffff000, 0xf0000000, 0xfd91f000,
                      0x33ffff000ULL, UINT64_MAX - 4095};
    for (unsigned i = 0; i < sizeof(bad)/sizeof(bad[0]); ++i)
        assert(shim_allocate_pages(2, 2, 2, &bad[i]) == EFI_NOT_FOUND);
    addr = 0x100000000ULL;
    uint64_t pages = 0x1f0000000ULL >> 12;
    assert(shim_allocate_pages(2, 2, pages, &addr) == EFI_SUCCESS);
    assert(shim_allocate_pages(2, 2, 1, &addr) == EFI_NOT_FOUND);
    efi_memory_descriptor map[CYBERT_MAP_MAX];
    uint64_t len = sizeof(map), cursor = h.dram_base;
    assert(shim_get_memory_map(&len, map, NULL, NULL, NULL) == EFI_SUCCESS);
    for (unsigned i = 0; i < len/sizeof(*map); ++i) {
        assert(map[i].phys_start == cursor && map[i].pages);
        if (cursor == addr)
            assert(map[i].type == EFI_LOADER_DATA && map[i].pages == pages);
        cursor += map[i].pages << 12;
    }
    assert(cursor == h.dram_base + h.dram_size);
    assert(shim_free_pages(addr, pages) == EFI_SUCCESS);
    h.fb.phys_base = 0xa0000001;
    h.pstore_pa = 0xb0000000;
    h.pstore_size = 4096;
    addr = 0xa0000000;
    assert(shim_allocate_pages(2, 2, 1, &addr) == EFI_NOT_FOUND);
    addr = h.pstore_pa;
    assert(shim_allocate_pages(2, 2, 1, &addr) == EFI_NOT_FOUND);
    struct fdt_reservations extra = {
        .count = 2, .ranges = {{0x180000000, 0x180002000}, {0x52001000, 0x52002000}}
    };
    g_cfg.reserved = &extra;
    addr = 0x17ffff000;
    assert(shim_allocate_pages(2, 2, 2, &addr) == EFI_NOT_FOUND);
    addr = 0x52001fff;
    assert(shim_allocate_pages(1, 2, 1, &addr) == EFI_OUT_OF_RESOURCES);
    assert(addr == 0x52001fff && g_alloc_cur == 0x52001000);
    assert(shim_allocate_pages(0, 2, 1, &addr) == EFI_SUCCESS && addr == 0x52002000);
    assert(g_alloc_cur == 0x52003000);
    extra.incomplete = 1;
    assert(!shim_map(map));
    assert(shim_allocate_pages(0, 2, 1, &addr) == EFI_OUT_OF_RESOURCES);
    assert(addr == 0x52002000 && g_alloc_cur == 0x52003000);
    extra.incomplete = 0;
    extra.count = FDT_MAX_RESERVED + 1;
    assert(!shim_map(map));
    g_cfg.reserved = NULL;
    h.dram_size = UINT64_MAX;
    assert(!shim_map(map));
    /* A DT reservation inside the framebuffer takes precedence over WC. */
    h.dram_size = 12ULL << 30;
    h.fb.phys_base = 0xa0000000;
    h.fb.size = 0x4000;
    extra.count = 1;
    extra.ranges[0].start = 0xa0001000;
    extra.ranges[0].end = 0xa0002000;
    g_cfg.reserved = &extra;
    int found = 0;
    unsigned count = shim_map(map);
    for (unsigned i = 0; i < count; ++i) {
        if (map[i].phys_start == 0xa0001000) {
            assert(map[i].type == EFI_RESERVED_MEM && map[i].attribute == EFI_MEMORY_WB);
            found = 1;
        }
    }
    assert(found);
    assert(!cybert_map(NULL, h.dram_base, h.dram_size, g_cfg.alloc_limit,
                       0, 0, 0, 0, (struct cybert_range){0, 0}, NULL));
    return 0;
}
