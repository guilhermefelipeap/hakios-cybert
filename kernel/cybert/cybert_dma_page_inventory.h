#ifndef CYBERT_DMA_PAGE_INVENTORY_H
#define CYBERT_DMA_PAGE_INVENTORY_H
#include <stdint.h>

/* Pure inventory validation. The callback must refer to a held allocation;
 * this function itself neither pins pages nor creates a DMA mapping. */
typedef int (*cybert_dma_page_query)(void *, uint64_t, uint64_t *, uint64_t *);
static inline int cybert_dma_inventory_pair(cybert_dma_page_query query,
    void *a, void *b, uint64_t bytes, unsigned page, uint64_t *pages, unsigned capacity)
{
    if (!query || !a || !b || a == b || !pages ||
        (page != 4096u && page != 16384u) || !bytes || bytes % page ||
        bytes / page > 4096u || bytes / page > capacity / 2u)
        return -1;
    unsigned count = (unsigned)(bytes / page);
    for (unsigned buffer = 0; buffer < 2; ++buffer) {
        for (unsigned i = 0; i < count; ++i) {
            uint64_t pa = 0, length = 0;
            if (query(buffer ? b : a, (uint64_t)i * page, &pa, &length) ||
                !pa || (pa & (page - 1u)) || length < page || pa > UINT64_MAX - page)
                return -1;
            unsigned n = buffer * count + i;
            for (unsigned j = 0; j < n; ++j)
                if (pages[j] == pa) return -1;
            pages[n] = pa;
        }
    }
    return 0;
}
#endif
