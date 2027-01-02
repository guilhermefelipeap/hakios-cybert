#include <assert.h>
#include <stdio.h>
#include "../cybert_presenter.h"
#include "../mt6897_ovl.h"

int main(void)
{
    struct cybert_surface a = {0x80000000, 4992u * 2712u, 1220, 2712, 4992};
    struct cybert_surface b = a;
    b.address += 0x1000000;
    struct cybert_surface invalid = b;
    struct cybert_presenter p;
    unsigned back = 7;
    invalid.address = a.address + 64;
    assert(cybert_presenter_init(&p, &a, &invalid) == -1);
    invalid = b; invalid.pitch = 4876;
    assert(cybert_presenter_init(&p, &a, &invalid) == -1);
    invalid = b; invalid.bytes--;
    assert(cybert_presenter_init(&p, &a, &invalid) == -1);
    invalid = b; invalid.address = (UINT64_C(1) << 36) - 64;
    assert(cybert_presenter_init(&p, &a, &invalid) == -1);
    invalid = b; invalid.address++;
    assert(cybert_presenter_init(&p, &a, &invalid) == -1);
    invalid = b; invalid.width = 2712;
    assert(cybert_presenter_init(&p, &a, &invalid) == -1);
    assert(cybert_presenter_init(&p, &a, &b) == 0);
    assert(cybert_presenter_begin(&p, 0, 0, &back) == -1 && back == 7);
    /* 120 synthetic frames at a nominal 60 Hz, with explicit completion. */
    for (uint64_t id = 1; id <= 120; ++id) {
        uint64_t start = (id - 1) * UINT64_C(16666667);
        assert(cybert_presenter_begin(&p, id, start, &back) == 0);
        assert(back == (p.front ^ 1u));
        assert(cybert_presenter_request(&p, id, start) == -1);
        assert(cybert_presenter_composed(&p, id, start + 2000000) == 0);
        assert(cybert_presenter_request(&p, id, start + 1000000) == -1);
        assert(cybert_presenter_request(&p, id, start + 3000000) == 0);
        assert(p.presented == id - 1);
        assert(cybert_presenter_begin(&p, id + 1, start + 4000000, &back) == -1);
        assert(cybert_presenter_drop(&p, id, start + 4000000) == -1);
        assert(cybert_presenter_confirm(&p, id, start + 6000000, p.buffers[p.front].address) == -1);
        assert(cybert_presenter_confirm(&p, id + 1, start + 6000000, p.buffers[back].address) == -1);
        assert(cybert_presenter_confirm(&p, id, start + 6000000, p.buffers[back].address) == 0);
        assert(p.front == back && p.completed_latency_ns == 6000000);
        assert(cybert_presenter_confirm(&p, id, start + 6000000, p.buffers[back].address) == -1);
    }
    assert(p.submitted == 120 && p.composed == 120 && p.requested == 120 && p.presented == 120);
    assert(cybert_presenter_begin(&p, 121, p.last_ns, &back) == 0);
    assert(cybert_presenter_drop(&p, 121, p.last_ns) == 0);
    assert(cybert_presenter_begin(&p, 121, p.last_ns, &back) == -1);
    assert(cybert_presenter_begin(&p, 122, p.last_ns - 1, &back) == -1);
    assert(cybert_presenter_begin(&p, 122, p.last_ns, &back) == 0);
    assert(cybert_presenter_composed(&p, 122, p.last_ns) == 0);
    assert(cybert_presenter_drop(&p, 122, p.last_ns) == 0);
    assert(p.dropped == 2 && p.presented == 120 && p.phase == CYBERT_IDLE);
    puts("Cybert presenter: geometry + 120 synthetic frames + ownership/drop checks OK");
    return 0;
}
