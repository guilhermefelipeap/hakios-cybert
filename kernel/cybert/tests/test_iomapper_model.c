#include <assert.h>
#include <stdio.h>
#include "../cybert_iomapper_model.h"

int main(void)
{
    static uint64_t pages[827], translations[3308];
    struct cybert_iomapper_table t = {0, 0, 0, 3308, translations};
    const uint64_t base = UINT64_C(0x10000000);
    for (unsigned i = 0; i < 827; ++i) pages[i] = UINT64_C(0x180000000) + (uint64_t)i * 32768;
    assert(cybert_iomapper_map(&t, base, pages, 827, 16384) == 0);
    assert(t.count == 3308 && t.generation == 1);
    uint64_t physical = 0;
    for (unsigned i = 0; i < 3308; ++i) {
        uint64_t iova = base + i * UINT64_C(4096);
        assert(cybert_iomapper_lookup(&t, 1, iova + 4095, &physical) == 0);
        assert(physical == pages[i / 4] + (i % 4) * 4096u + 4095u && physical != iova + 4095);
    }
    assert(cybert_iomapper_lookup(&t, 1, base + 13549568, &physical) == -1);
    assert(cybert_iomapper_unmap(&t, 1, 0) == -1);
    assert(cybert_iomapper_map(&t, base, pages, 827, 16384) == -1);
    assert(cybert_iomapper_unmap(&t, 1, 1) == 0);
    assert(cybert_iomapper_lookup(&t, 1, base, &physical) == -1);
    assert(cybert_iomapper_map(&t, base, pages, 827, 16384) == 0);
    assert(cybert_iomapper_lookup(&t, 1, base, &physical) == -1);
    assert(cybert_iomapper_unmap(&t, 2, 1) == 0);
    pages[1] = pages[0];
    assert(cybert_iomapper_map(&t, base, pages, 827, 16384) == -1);
    pages[1] = UINT64_C(0x180008000);
    assert(cybert_iomapper_map(&t, CYBERT_IOMAPPER_LIMIT - 4096, pages, 827, 16384) == -1);
    puts("Cybert IOMapper software model: nonidentity 4K translation + stale generation + quiesce OK");
    return 0;
}
