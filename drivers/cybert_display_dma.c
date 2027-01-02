#include "cybert_display_dma.h"
#include "cybert_display_topology.h"
#include "mt6897_ovl.h"

static int overlap(uint64_t a, uint64_t na, uint64_t b, uint64_t nb)
{
    /* Inputs previously checked for overflow. */
    return a < b + nb && b < a + na;
}

static int valid(const struct cybert_dma_buffer *b, unsigned mask)
{
    /* Conservative model ceiling from older MT6897 display IOMMU source.
     * This is not an allocation aperture or live hardware capability. */
    const uint64_t device_limit = UINT64_C(1) << 34;
    if (!b || !b->runs || !b->run_count || b->run_count > CYBERT_DMA_MAX_RUNS ||
        !b->cpu_va || !b->domain_cookie || !b->generation ||
        b->provider_base != CYBERT_DISPLAY_IOMMU_BASE ||
        (b->route_mask & mask) != mask || (b->route_mask & ~0xffu) ||
        (b->page_bytes != 4096u && b->page_bytes != 16384u) ||
        (b->allocation_page_bytes != 4096u && b->allocation_page_bytes != 16384u) ||
        b->allocation_page_bytes < b->page_bytes ||
        b->pitch < CYBERT_PANEL_WIDTH * 4u || (b->pitch & 3u) || b->pitch > 0xffffu)
        return 0;
    uint64_t align = b->page_bytes - 1u;
    uint64_t alloc_align = b->allocation_page_bytes - 1u;
    uint64_t span = (uint64_t)b->pitch * CYBERT_PANEL_HEIGHT;
    uint64_t bytes = (span + alloc_align) & ~alloc_align;
    uint64_t base = b->runs[0].iova;
    if (b->mapped_bytes != bytes || (b->cpu_va & alloc_align) ||
        bytes > UINTPTR_MAX - b->cpu_va || !base || (base & align) ||
        base >= device_limit || bytes > device_limit - base)
        return 0;
    uint64_t consumed = 0;
    for (unsigned i = 0; i < b->run_count; ++i) {
        const struct cybert_dma_run *r = &b->runs[i];
        if (r->iova != base + consumed || !r->physical || !r->bytes ||
            ((r->physical | r->bytes) & align) || r->bytes > bytes - consumed ||
            r->bytes > UINT64_MAX - r->physical)
            return 0;
        for (unsigned j = 0; j < i; ++j)
            if (overlap(r->physical, r->bytes, b->runs[j].physical, b->runs[j].bytes))
                return 0;
        consumed += r->bytes;
    }
    return consumed == bytes;
}

int cybert_dma_model_presenter(struct cybert_presenter *out,
                              const struct cybert_dma_buffer *a,
                              const struct cybert_dma_buffer *b,
                              unsigned mask)
{
    if (!out || !mask || (mask & ~0xffu) || !valid(a, mask) || !valid(b, mask) ||
        a->domain_cookie != b->domain_cookie || a->generation != b->generation ||
        a->page_bytes != b->page_bytes || a->allocation_page_bytes != b->allocation_page_bytes ||
        a->pitch != b->pitch ||
        overlap(a->cpu_va, a->mapped_bytes, b->cpu_va, b->mapped_bytes) ||
        overlap(a->runs[0].iova, a->mapped_bytes, b->runs[0].iova, b->mapped_bytes))
        return -1;
    for (unsigned i = 0; i < a->run_count; ++i)
        for (unsigned j = 0; j < b->run_count; ++j)
            if (overlap(a->runs[i].physical, a->runs[i].bytes,
                        b->runs[j].physical, b->runs[j].bytes))
                return -1;
    const struct cybert_surface front = {a->runs[0].iova, a->mapped_bytes,
                                         CYBERT_PANEL_WIDTH, CYBERT_PANEL_HEIGHT, a->pitch};
    const struct cybert_surface back = {b->runs[0].iova, b->mapped_bytes,
                                        CYBERT_PANEL_WIDTH, CYBERT_PANEL_HEIGHT, b->pitch};
    return cybert_presenter_init(out, &front, &back);
}

static int inventory_matches(const struct cybert_dma_buffer *b,
                             const uint64_t *pages, unsigned count)
{
    if (!pages || count != b->mapped_bytes / b->allocation_page_bytes)
        return 0;
    uint64_t logical = 0;
    for (unsigned i = 0; i < b->run_count; ++i) {
        const struct cybert_dma_run *r = &b->runs[i];
        for (uint64_t off = 0; off < r->bytes; off += b->page_bytes) {
            uint64_t n = logical / b->allocation_page_bytes;
            uint64_t intra = logical % b->allocation_page_bytes;
            if (n >= count || !pages[n] ||
                (pages[n] & (b->allocation_page_bytes - 1u)) ||
                pages[n] > UINT64_MAX - intra ||
                pages[n] + intra != r->physical + off)
                return 0;
            logical += b->page_bytes;
        }
    }
    return logical == b->mapped_bytes;
}

int cybert_dma_model_presenter_inventory(struct cybert_presenter *out,
    const struct cybert_dma_buffer *front, const struct cybert_dma_buffer *back,
    unsigned required_routes, const uint64_t *front_pages,
    const uint64_t *back_pages, unsigned pages_each)
{
    struct cybert_presenter candidate;
    if (!out || cybert_dma_model_presenter(&candidate, front, back, required_routes) ||
        !inventory_matches(front, front_pages, pages_each) ||
        !inventory_matches(back, back_pages, pages_each))
        return -1;
    *out = candidate;
    return 0;
}

int cybert_dma_pair_release(struct cybert_dma_pair *p)
{
    if (!p) return -1;
    if (p->state == CYBERT_DMA_EMPTY) return 0;
    if (p->state == CYBERT_DMA_ACTIVE &&
        (!p->backend.is_quiesced || p->backend.is_quiesced(p->backend.context) != 1))
        return -1;
    p->state = CYBERT_DMA_CLEANUP;
    /* No presenter may be used while cleanup is incomplete. */
    p->presenter = (struct cybert_presenter){0};
    for (int i = 1; i >= 0; --i) {
        if (p->leases[i].handle) {
            if (p->backend.release(p->backend.context, p->leases[i].handle))
                return -1;
            p->leases[i] = (struct cybert_dma_lease){0};
        }
    }
    *p = (struct cybert_dma_pair){0};
    return 0;
}

/* Called only after descriptor and pinned-inventory validation. Every required
 * route must report the same logical page, domain and generation. The backend
 * owns the stability of this observation throughout the lease; this is not
 * itself a device table walker or hardware verification. */
static int observations_match(const struct cybert_dma_backend *backend,
                              const struct cybert_dma_lease *lease, unsigned routes)
{
    const struct cybert_dma_buffer *b = &lease->mapping;
    for (unsigned route = 0; route < 8; ++route) {
        if (!(routes & (1u << route))) continue;
        for (uint64_t off = 0; off < b->mapped_bytes; off += b->page_bytes) {
            struct cybert_dma_observation observed = {0};
            uint64_t expected = lease->pages[off / b->allocation_page_bytes] +
                                off % b->allocation_page_bytes;
            if (backend->observe(backend->context, route, b->runs[0].iova + off, &observed) ||
                observed.physical != expected || observed.domain_cookie != b->domain_cookie ||
                observed.generation != b->generation || observed.readable != 1)
                return 0;
        }
    }
    return 1;
}

int cybert_dma_pair_acquire(struct cybert_dma_pair *p, const struct cybert_dma_backend *b,
                            unsigned routes)
{
    if (!p || p->state != CYBERT_DMA_EMPTY || !b || !b->acquire || !b->release ||
        !b->is_quiesced || !b->observe || !routes || (routes & ~0xffu)) return -1;
    p->backend = *b;
    p->required_routes = routes;
    p->state = CYBERT_DMA_CLEANUP;
    for (unsigned i = 0; i < 2; ++i) {
        int rc = b->acquire(b->context, i, &p->leases[i]);
        if (rc || !p->leases[i].handle) goto fail;
    }
    if (p->leases[0].page_count != p->leases[1].page_count ||
        cybert_dma_model_presenter_inventory(&p->presenter,
            &p->leases[0].mapping, &p->leases[1].mapping, routes,
            p->leases[0].pages, p->leases[1].pages, p->leases[0].page_count) ||
        !observations_match(b, &p->leases[0], routes) ||
        !observations_match(b, &p->leases[1], routes)) goto fail;
    p->state = CYBERT_DMA_READY;
    return 0;
fail:
    /* If rollback fails, state remains CLEANUP and the caller must retry.
     * A backend must issue distinct lease handles for successful acquires. */
    (void)cybert_dma_pair_release(p);
    return -1;
}

int cybert_dma_pair_activate(struct cybert_dma_pair *p)
{
    if (!p || p->state != CYBERT_DMA_READY) return -1;
    if (!observations_match(&p->backend, &p->leases[0], p->required_routes) ||
        !observations_match(&p->backend, &p->leases[1], p->required_routes)) {
        (void)cybert_dma_pair_release(p);
        return -1;
    }
    p->state = CYBERT_DMA_ACTIVE;
    return 0;
}
