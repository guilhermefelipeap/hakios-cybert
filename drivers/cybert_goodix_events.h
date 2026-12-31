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
#endif
