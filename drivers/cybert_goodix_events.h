#ifndef CYBERT_GOODIX_EVENTS_H
#define CYBERT_GOODIX_EVENTS_H
#include "cybert_goodix_spi.h"

enum goodix_action { GOODIX_DOWN = 1, GOODIX_MOVE, GOODIX_UP };
struct goodix_event {
    uint16_t x, y; /* normalized 0..65535 */
    uint8_t id, action;
};
struct goodix_tracker {
    uint16_t x, y;
    uint8_t id, active, wait_empty;
};

/* Zero-initialize tracker. One primary finger owns the gesture. A replacement
 * contact cannot activate a button until all fingers have lifted.
 * Return 1 for one event, 0 for no change, -1 for invalid input. */
int cybert_goodix_event(struct goodix_tracker *tracker, const uint8_t *packet,
                        size_t length, struct goodix_event *event);

/* Optional host-timed recovery. Zero-initialize; use a monotonic ms clock.
 * Poll even when IRQs stop. Timeout must be in 1..INT32_MAX milliseconds.
 * After a timeout, wait for an empty touch report before accepting a new DOWN.
 */
struct goodix_timed_tracker {
    struct goodix_tracker touch;
    uint32_t last_touch_ms;
};
int cybert_goodix_timed_event(struct goodix_timed_tracker *tracker,
                              const uint8_t *packet, size_t length,
                              uint32_t now_ms, struct goodix_event *event);
int cybert_goodix_timeout(struct goodix_timed_tracker *tracker, uint32_t now_ms,
                          uint32_t timeout_ms, struct goodix_event *event);
#endif
