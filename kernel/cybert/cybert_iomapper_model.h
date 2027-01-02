#ifndef CYBERT_IOMAPPER_MODEL_H
#define CYBERT_IOMAPPER_MODEL_H
#include <stdint.h>
#include <stddef.h>

/* Software table only. No device consumes these IOVAs. No IOMapper class or
 * global system mapper is registered. Caller serializes and owns storage. */
#define CYBERT_IOMAPPER_UNIT 4096u
#define CYBERT_IOMAPPER_LIMIT (UINT64_C(1) << 34)
struct cybert_iomapper_table {
    uint64_t base, generation;
    size_t count, capacity;
    uint64_t *translations;
};

static inline int cybert_iomapper_map(struct cybert_iomapper_table *t,
    uint64_t base, const uint64_t *pages, size_t count, unsigned page_bytes)
{
    if (!t || !t->translations || t->count || !pages || !count ||
        (page_bytes != 4096u && page_bytes != 16384u) || !base ||
        (base & (CYBERT_IOMAPPER_UNIT - 1u)) || base >= CYBERT_IOMAPPER_LIMIT ||
        t->generation == UINT64_MAX || count > (CYBERT_IOMAPPER_LIMIT - base) / page_bytes ||
        count > t->capacity / (page_bytes / CYBERT_IOMAPPER_UNIT)) return -1;
    /* Check every source page before mutating the table. */
    for (size_t i = 0; i < count; ++i) {
        if (!pages[i] || (pages[i] & (page_bytes - 1u)) || pages[i] > UINT64_MAX - page_bytes ||
            pages[i] == base + (uint64_t)i * page_bytes) return -1;
        for (size_t j = 0; j < i; ++j)
            if (pages[j] == pages[i]) return -1;
    }
    size_t n = 0;
    for (size_t i = 0; i < count; ++i)
        for (unsigned k = 0; k < page_bytes; k += CYBERT_IOMAPPER_UNIT)
            t->translations[n++] = pages[i] + k;
    t->base = base;
    t->count = n;
    ++t->generation;
    return 0;
}

static inline int cybert_iomapper_lookup(const struct cybert_iomapper_table *t,
    uint64_t generation, uint64_t iova, uint64_t *physical)
{
    if (!t || !physical || !t->count || t->generation != generation || iova < t->base) return -1;
    uint64_t off = iova - t->base;
    if (off / CYBERT_IOMAPPER_UNIT >= t->count) return -1;
    *physical = t->translations[off / CYBERT_IOMAPPER_UNIT] + off % CYBERT_IOMAPPER_UNIT;
    return 0;
}

static inline int cybert_iomapper_unmap(struct cybert_iomapper_table *t, uint64_t generation, int quiesced)
{
    if (!t || !t->count || generation != t->generation || quiesced != 1) return -1;
    for (size_t i = 0; i < t->count; ++i) t->translations[i] = 0;
    t->base = 0;
    t->count = 0;
    return 0;
}
#endif
