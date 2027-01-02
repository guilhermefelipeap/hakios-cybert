#ifndef CYBERT_PRESENTER_H
#define CYBERT_PRESENTER_H
#include <stdint.h>

/* Diagnostic double-buffer ownership contract; caller serializes access.
 * Successful init is required before use; buffer a must already be owned by
 * the display and b must be free. Caller guarantees real allocation, mapping,
 * cache maintenance and exclusive access. No hardware writes or implicit
 * scanout acknowledgement. Never substitute an OVL register write/readback
 * for an independent scanout-completion event. */
enum cybert_present_phase { CYBERT_IDLE, CYBERT_DRAWING, CYBERT_COMPOSED, CYBERT_PENDING };
struct cybert_surface {
    uint64_t address, bytes; /* device-side address in this model, never CPU VA */
    uint32_t width, height, pitch;
};
struct cybert_presenter {
    struct cybert_surface buffers[2];
    enum cybert_present_phase phase;
    unsigned front;
    uint64_t last_id, last_ns, start_ns, completed_latency_ns;
    uint64_t submitted, composed, requested, presented, dropped;
};
int cybert_presenter_init(struct cybert_presenter *p, const struct cybert_surface *a,
                          const struct cybert_surface *b);
int cybert_presenter_begin(struct cybert_presenter *p, uint64_t id, uint64_t now_ns,
                           unsigned *back);
int cybert_presenter_composed(struct cybert_presenter *p, uint64_t id, uint64_t now_ns);
int cybert_presenter_request(struct cybert_presenter *p, uint64_t id, uint64_t now_ns);
/* Called only after independent confirmation of the exact pending scanout. */
int cybert_presenter_confirm(struct cybert_presenter *p, uint64_t id, uint64_t now_ns,
                             uint64_t observed_address);
/* An in-flight scanout cannot be dropped/reused without confirmation. */
int cybert_presenter_drop(struct cybert_presenter *p, uint64_t id, uint64_t now_ns);
#endif
