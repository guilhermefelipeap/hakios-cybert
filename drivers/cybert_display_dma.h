#ifndef CYBERT_DISPLAY_DMA_H
#define CYBERT_DISPLAY_DMA_H
#include <stdint.h>
#include "cybert_presenter.h"

/* Host-testable mapping descriptor, not an IOMMU driver. In a future XNU
 * adapter these values must come from the actual pinned allocation and DMA
 * mapping API, not OVL register readback or guessed identity mappings. */
#define CYBERT_DMA_MAX_RUNS 256u
struct cybert_dma_run {
    uint64_t iova, physical, bytes;
};

struct cybert_dma_buffer {
    uintptr_t cpu_va; /* mapped CPU address, never programmed into OVL */
    uint64_t mapped_bytes, domain_cookie, generation;
    uint32_t provider_base, page_bytes, pitch; /* page_bytes: translation granule */
    unsigned route_mask; /* bit i: mapping covers cybert_ovl_routes[i] */
    unsigned run_count;
    const struct cybert_dma_run *runs;
    uint32_t allocation_page_bytes; /* independently pinned CPU page size */
};

/* Model-only preflight: verifies descriptor arithmetic, route coverage,
 * distinct physical pages and distinct CPU/IOVA spans. On failure leaves
 * output untouched. Does not pin/map/clean memory or validate live tables.
 * Domain, generation and routes are caller assertions, not authentication.
 * No permission to write hardware follows from success. */
int cybert_dma_model_presenter(struct cybert_presenter *out,
                              const struct cybert_dma_buffer *front,
                              const struct cybert_dma_buffer *back,
                              unsigned required_routes);

/* Additional preflight against independently enumerated pinned physical
 * allocation pages, in logical buffer order (zero offset first). Both arrays must
 * remain valid while the mapping is held. Does not verify live IOMMU tables. */
int cybert_dma_model_presenter_inventory(struct cybert_presenter *out,
    const struct cybert_dma_buffer *front, const struct cybert_dma_buffer *back,
    unsigned required_routes, const uint64_t *front_pages,
    const uint64_t *back_pages, unsigned pages_each);

/* Host-only lifetime contract. A backend acquires an opaque lease for each
 * pinned and mapped buffer; its release must unmap before unpinning/freeing.
 * An acquire error with a nonzero lease still transfers cleanup ownership.
 * Failed release retains the lease for retry, never for reuse. The backend
 * must keep the returned run/page arrays valid until release succeeds. */
struct cybert_dma_lease {
    void *handle;
    struct cybert_dma_buffer mapping;
    const uint64_t *pages;
    unsigned page_count;
};
/* Abstract observation from an independent translation reader. In the host
 * tests this is synthetic; an actual backend must not echo the claimed runs. */
struct cybert_dma_observation {
    uint64_t physical, domain_cookie, generation;
    unsigned readable;
};
struct cybert_dma_backend {
    void *context;
    int (*acquire)(void *, unsigned, struct cybert_dma_lease *);
    int (*release)(void *, void *);
    /* Must report independent stop/drain evidence, not register readback. */
    int (*is_quiesced)(void *);
    int (*observe)(void *, unsigned route, uint64_t iova,
                   struct cybert_dma_observation *);
};
enum cybert_dma_pair_state {
    CYBERT_DMA_EMPTY, CYBERT_DMA_READY, CYBERT_DMA_ACTIVE, CYBERT_DMA_CLEANUP
};
struct cybert_dma_pair {
    enum cybert_dma_pair_state state;
    unsigned required_routes;
    struct cybert_dma_backend backend;
    struct cybert_dma_lease leases[2];
    struct cybert_presenter presenter;
};
/* Zero-initialize once, serialize calls, do not copy live pairs. Observations
 * are required before READY and again before ACTIVE. No real
 * mapping or hardware access is implemented by these functions. */
int cybert_dma_pair_acquire(struct cybert_dma_pair *, const struct cybert_dma_backend *, unsigned);
int cybert_dma_pair_activate(struct cybert_dma_pair *);
int cybert_dma_pair_release(struct cybert_dma_pair *);
#endif
