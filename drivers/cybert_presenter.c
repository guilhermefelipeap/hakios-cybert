#include "cybert_presenter.h"
#include "mt6897_ovl.h"

static int valid(const struct cybert_surface *s)
{
    const uint64_t limit = UINT64_C(1) << 36;
    return s && s->address && !(s->address & 63u) && s->address < limit &&
        s->width == CYBERT_PANEL_WIDTH && s->height == CYBERT_PANEL_HEIGHT &&
        s->pitch >= s->width * 4u && !(s->pitch & 3u) && s->pitch <= 0xffffu &&
        s->bytes >= (uint64_t)s->height * s->pitch && s->bytes <= limit - s->address;
}

int cybert_presenter_init(struct cybert_presenter *p, const struct cybert_surface *a,
                          const struct cybert_surface *b)
{
    if (!p || !valid(a) || !valid(b) || a->pitch != b->pitch ||
        (a->address < b->address + b->bytes && b->address < a->address + a->bytes))
        return -1;
    struct cybert_presenter initial = {0};
    initial.buffers[0] = *a;
    initial.buffers[1] = *b;
    *p = initial;
    return 0;
}

static int matches(const struct cybert_presenter *p, uint64_t id, uint64_t ns,
                   enum cybert_present_phase phase)
{
    return p && p->phase == phase && p->last_id == id && ns >= p->last_ns;
}

int cybert_presenter_begin(struct cybert_presenter *p, uint64_t id, uint64_t ns, unsigned *back)
{
    if (!p || !back || p->phase != CYBERT_IDLE || id <= p->last_id || ns < p->last_ns)
        return -1;
    p->last_id = id;
    p->start_ns = p->last_ns = ns;
    p->phase = CYBERT_DRAWING;
    ++p->submitted;
    *back = p->front ^ 1u;
    return 0;
}

int cybert_presenter_composed(struct cybert_presenter *p, uint64_t id, uint64_t ns)
{
    if (!matches(p, id, ns, CYBERT_DRAWING)) return -1;
    p->last_ns = ns;
    p->phase = CYBERT_COMPOSED;
    ++p->composed;
    return 0;
}

int cybert_presenter_request(struct cybert_presenter *p, uint64_t id, uint64_t ns)
{
    if (!matches(p, id, ns, CYBERT_COMPOSED)) return -1;
    p->last_ns = ns;
    p->phase = CYBERT_PENDING;
    ++p->requested;
    return 0;
}

int cybert_presenter_confirm(struct cybert_presenter *p, uint64_t id, uint64_t ns,
                             uint64_t observed_address)
{
    if (!matches(p, id, ns, CYBERT_PENDING) ||
        observed_address != p->buffers[p->front ^ 1u].address) return -1;
    p->front ^= 1u;
    p->phase = CYBERT_IDLE;
    p->last_ns = ns;
    p->completed_latency_ns = ns - p->start_ns;
    ++p->presented;
    return 0;
}

int cybert_presenter_drop(struct cybert_presenter *p, uint64_t id, uint64_t ns)
{
    if (!matches(p, id, ns, CYBERT_DRAWING) && !matches(p, id, ns, CYBERT_COMPOSED))
        return -1;
    p->phase = CYBERT_IDLE;
    p->last_ns = ns;
    ++p->dropped;
    return 0;
}
