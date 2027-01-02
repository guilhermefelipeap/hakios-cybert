#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../cybert_display_dma.h"
#include "../cybert_display_topology.h"

struct mock_backend {
    struct cybert_dma_lease leases[2];
    unsigned acquired, released, order[4];
    int acquire_fail, release_fail, quiesced;
    unsigned observations, observation_fault;
};
static int mock_acquire(void *ctx, unsigned index, struct cybert_dma_lease *out)
{
    struct mock_backend *m = ctx;
    ++m->acquired;
    *out = m->leases[index];
    /* Error after creating a lease: rollback still owns it. */
    return m->acquire_fail == (int)index + 1 ? -1 : 0;
}
static int mock_release(void *ctx, void *handle)
{
    struct mock_backend *m = ctx;
    unsigned index = handle == m->leases[0].handle ? 0u : 1u;
    assert(handle == m->leases[index].handle);
    if (m->release_fail == (int)index + 1) return -1;
    assert(m->released < 4);
    m->order[m->released++] = index;
    return 0;
}
static int mock_quiesced(void *ctx) { return ((struct mock_backend *)ctx)->quiesced; }
static int mock_observe(void *ctx, unsigned route, uint64_t iova,
                        struct cybert_dma_observation *out)
{
    struct mock_backend *m = ctx;
    ++m->observations;
    /* Separate synthetic translation fixture: never inspect lease runs/pages. */
    const uint64_t bases[] = {0x10000000, 0x20000000};
    const uint64_t physical[][2] = {{UINT64_C(0x180000000), UINT64_C(0x280000000)},
                                    {UINT64_C(0x380000000), UINT64_C(0x480000000)}};
    for (unsigned i = 0; i < 2; ++i) {
        if (iova < bases[i] || iova - bases[i] >= 13549568u) continue;
        uint64_t off = iova - bases[i];
        unsigned segment = off >= 0x400000u;
        *out = (struct cybert_dma_observation){physical[i][segment] + off -
               (segment ? 0x400000u : 0), 7, 1, 1};
        /* Inject problems at the last translation of the last route/buffer. */
        if (route == 7 && i == 1 && off == 13549568u - 4096u) {
            switch (m->observation_fault) {
            case 1: return -1;
            case 2: out->physical += 4096; break;
            case 3: out->generation++; break;
            case 4: out->domain_cookie++; break;
            case 5: out->readable = 0; break;
            default: break;
            }
        }
        return 0;
    }
    return -1;
}

int main(void)
{
    const uint32_t pitch = 4992, page = 4096;
    const uint64_t bytes = ((uint64_t)pitch * 2712u + page - 1u) & ~(uint64_t)(page - 1u);
    const uint64_t part = 0x400000;
    const unsigned active_sample_routes = 0x77u; /* six active Android OVLs; model only */
    struct cybert_dma_run ar[2] = {{0x10000000, 0x180000000, part},
                                   {0x10000000 + part, 0x280000000, bytes - part}};
    struct cybert_dma_run br[2] = {{0x20000000, 0x380000000, part},
                                   {0x20000000 + part, 0x480000000, bytes - part}};
    struct cybert_dma_buffer a = {0x40000000, bytes, 7, 1, CYBERT_DISPLAY_IOMMU_BASE,
                                  page, pitch, 0xff, 2, ar, page};
    struct cybert_dma_buffer b = {0x50000000, bytes, 7, 1, CYBERT_DISPLAY_IOMMU_BASE,
                                  page, pitch, 0xff, 2, br, page};
    struct cybert_presenter p;
    assert(cybert_dma_model_presenter(&p, &a, &b, active_sample_routes) == 0);
    assert(p.buffers[0].address == ar[0].iova && p.buffers[1].address == br[0].iova);
    unsigned back = 0;
    assert(cybert_presenter_begin(&p, 1, 0, &back) == 0 && back == 1);
    assert(cybert_presenter_composed(&p, 1, 1) == 0);
    assert(cybert_presenter_request(&p, 1, 2) == 0);
    assert(cybert_presenter_confirm(&p, 1, 3, b.cpu_va) == -1);
    assert(cybert_presenter_confirm(&p, 1, 3, br[0].physical) == -1);
    assert(cybert_presenter_confirm(&p, 1, 3, br[0].iova) == 0);
    assert(p.front == 1 && p.presented == 1);

    unsigned char saved[sizeof(p)];
    memcpy(saved, &p, sizeof(p));
    struct cybert_dma_buffer bad = b;
#define REJECT() do { assert(cybert_dma_model_presenter(&p, &a, &bad, active_sample_routes) == -1); \
                      assert(memcmp(saved, &p, sizeof(p)) == 0); bad = b; } while (0)
    bad.provider_base = CYBERT_MDP_IOMMU_BASE; REJECT();
    bad.route_mask = 0x7; REJECT();
    bad.domain_cookie++; REJECT();
    bad.generation++; REJECT();
    bad.cpu_va = a.cpu_va; REJECT();
    bad.cpu_va = UINTPTR_MAX & ~(uintptr_t)(page - 1u); REJECT();
    bad.mapped_bytes -= page; REJECT();
    bad.run_count = 1; REJECT();
    bad.run_count = CYBERT_DMA_MAX_RUNS + 1; REJECT();
    bad.page_bytes = 8192; REJECT();
    bad.allocation_page_bytes = 0; REJECT();
    bad.allocation_page_bytes = 8192; REJECT();
    bad.pitch = 4881; REJECT();
    br[1].iova += page; REJECT(); br[1].iova -= page;
    uint64_t phys = br[1].physical;
    br[1].physical = ar[1].physical; REJECT();
    br[1].physical = br[0].physical; REJECT();
    br[1].physical = UINT64_MAX & ~(uint64_t)(page - 1u); REJECT();
    br[1].physical = phys;
    br[0].iova = ar[0].iova; br[1].iova = br[0].iova + part; REJECT();
    br[0].iova = (UINT64_C(1) << 34) - page; br[1].iova = br[0].iova + part; REJECT();
    br[0].iova = UINT64_C(1) << 34; br[1].iova = br[0].iova + part; REJECT();
    br[0].iova = 0x20000000; br[1].iova = br[0].iova + part;
    assert(cybert_dma_model_presenter(&p, &a, &b, 0) == -1);
    assert(cybert_dma_model_presenter(&p, &a, &b, 0x100) == -1);
    assert(cybert_dma_model_presenter(&p, &a, &b, 0xff) == 0);
    /* 16K model granule is separate from the real MT6897 IOMMU granule. */
    a.page_bytes = b.page_bytes = 16384;
    a.allocation_page_bytes = b.allocation_page_bytes = 16384;
    a.mapped_bytes = b.mapped_bytes = (bytes + 16383) & ~UINT64_C(16383);
    ar[1].bytes = br[1].bytes = a.mapped_bytes - part;
    assert(cybert_dma_model_presenter(&p, &a, &b, 0xff) == 0);
    /* Compare mapping claims with the ordered physical inventory, rather
     * than accepting an internally consistent but wrong mapping. */
    uint64_t ap[827], bp[827];
    unsigned count = (unsigned)(a.mapped_bytes / a.page_bytes);
    assert(count == 827);
    for (unsigned i = 0; i < count; ++i) {
        uint64_t off = (uint64_t)i * a.page_bytes;
        unsigned r = off >= part;
        ap[i] = ar[r].physical + off - (r ? part : 0);
        bp[i] = br[r].physical + off - (r ? part : 0);
    }
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == 0);
    memcpy(saved, &p, sizeof(p));
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count - 1) == -1);
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, bp, ap, count) == -1);
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, NULL, bp, count) == -1);
    ar[1].physical += a.page_bytes; /* still valid geometry, wrong physical page */
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == -1);
    assert(memcmp(saved, &p, sizeof(p)) == 0);
    ar[1].physical -= a.page_bytes;
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == 0);

    /* 827 held 16K CPU pages represented by 3308 4K translations.
     * Split a run inside a CPU page: no contiguity assumption about runs. */
    a.page_bytes = b.page_bytes = 4096;
    assert(a.mapped_bytes / a.page_bytes == 3308);
    struct cybert_dma_run split[3] = {
        {ar[0].iova, ar[0].physical, 4096},
        {ar[0].iova + 4096, ar[0].physical + 4096, part - 4096}, ar[1]};
    a.runs = split; a.run_count = 3;
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == 0);
    memcpy(saved, &p, sizeof(p));
    split[1].physical += 4096;
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == -1);
    assert(memcmp(saved, &p, sizeof(p)) == 0);
    split[1].physical -= 4096;
    a.cpu_va += 4096;
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == -1);
    a.cpu_va -= 4096;
    a.runs = ar; a.run_count = 2;
    a.mapped_bytes = bytes;
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == -1);
    a.mapped_bytes = b.mapped_bytes;
    assert(cybert_dma_model_presenter_inventory(&p, &a, &b, 0xff, ap, bp, count) == 0);

    struct mock_backend mock = {0};
    mock.leases[0] = (struct cybert_dma_lease){&a, a, ap, count};
    mock.leases[1] = (struct cybert_dma_lease){&b, b, bp, count};
    struct cybert_dma_backend backend = {&mock, mock_acquire, mock_release, mock_quiesced, mock_observe};
    struct cybert_dma_pair pair = {0};
    assert(cybert_dma_pair_activate(&pair) == -1);
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == 0);
    assert(mock.observations == 2u * 8u * 3308u);
    assert(pair.state == CYBERT_DMA_READY && mock.acquired == 2);
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == -1);
    assert(cybert_dma_pair_activate(&pair) == 0);
    assert(cybert_dma_pair_release(&pair) == -1 && mock.released == 0);
    assert(pair.state == CYBERT_DMA_ACTIVE);
    mock.quiesced = -1;
    assert(cybert_dma_pair_release(&pair) == -1 && mock.released == 0);
    mock.quiesced = 1;
    mock.release_fail = 1; /* back unmaps; front remains held */
    assert(cybert_dma_pair_release(&pair) == -1 && mock.released == 1);
    assert(pair.state == CYBERT_DMA_CLEANUP && pair.leases[0].handle && !pair.leases[1].handle);
    assert(cybert_dma_pair_activate(&pair) == -1);
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == -1);
    mock.release_fail = 0;
    assert(cybert_dma_pair_release(&pair) == 0 && pair.state == CYBERT_DMA_EMPTY);
    assert(mock.released == 2 && mock.order[0] == 1 && mock.order[1] == 0);
    assert(cybert_dma_pair_release(&pair) == 0 && mock.released == 2);
    mock.acquired = mock.released = 0;
    mock.acquire_fail = 2;
    mock.release_fail = 2;
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == -1);
    assert(pair.state == CYBERT_DMA_CLEANUP && mock.released == 0);
    mock.release_fail = 0;
    assert(cybert_dma_pair_release(&pair) == 0 && mock.released == 2);
    mock.acquired = mock.released = 0;
    mock.acquire_fail = 0;
    mock.leases[1].pages = ap; /* independent inventory rejects wrong buffer */
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == -1);
    assert(pair.state == CYBERT_DMA_EMPTY && mock.released == 2);
    mock.leases[1].pages = bp;
    for (unsigned fault = 1; fault <= 5; ++fault) {
        mock.acquired = mock.released = mock.observations = 0;
        mock.observation_fault = fault;
        assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == -1);
        assert(mock.observations == 2u * 8u * 3308u);
        assert(pair.state == CYBERT_DMA_EMPTY && mock.released == 2);
        assert(cybert_dma_pair_activate(&pair) == -1);
    }
    mock.observation_fault = 0;
    mock.acquired = mock.released = mock.observations = 0;
    backend.observe = NULL;
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == -1 && mock.acquired == 0);
    backend.observe = mock_observe;
    assert(cybert_dma_pair_acquire(&pair, &backend, 0xff) == 0);
    mock.observation_fault = 3; /* mapping generation changed after READY */
    assert(cybert_dma_pair_activate(&pair) == -1);
    assert(pair.state == CYBERT_DMA_EMPTY && mock.released == 2);
    mock.observation_fault = 0;
    mock.acquired = mock.released = mock.observations = 0;
    assert(cybert_dma_pair_acquire(&pair, &backend, active_sample_routes) == 0);
    assert(mock.observations == 2u * 6u * 3308u);
    assert(cybert_dma_pair_release(&pair) == 0);
    puts("Cybert display DMA model: nonidentity scatter runs + alias/route rejection OK");
    puts("Cybert display DMA model: ordered pinned-page inventory match OK");
    puts("Cybert display DMA model: 16K CPU / 4K translation granules OK");
    puts("Cybert display DMA model: lease rollback + quiesce + cleanup retry OK");
    puts("Cybert display DMA model: independent per-route translation fixture + fault rejection OK");
    return 0;
}
