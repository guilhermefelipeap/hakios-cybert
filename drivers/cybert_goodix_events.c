#include "cybert_goodix_events.h"

int cybert_goodix_event(struct goodix_tracker *t, const uint8_t *pkt,
                        size_t len, struct goodix_event *out)
{
    struct goodix_touch_frame frame;
    if (!t || !out || cybert_goodix_parse_frame(pkt, len, &frame))
        return -1;
    if (!(pkt[0] & 0x80u))
        return 0;
    if (!frame.count)
        t->wait_empty = 0;
    if (t->wait_empty)
        return 0;

    for (unsigned i = 0; i < frame.count; ++i) {
        const struct goodix_touch_point *pt = &frame.pts[i];
        if (t->active && t->id != pt->id)
            continue;
        uint16_t x = (uint32_t)pt->x * 65535u / GOODIX_PANEL_MAX_X;
        uint16_t y = (uint32_t)pt->y * 65535u / GOODIX_PANEL_MAX_Y;
        if (t->active && t->x == x && t->y == y)
            return 0;
        *out = (struct goodix_event){x, y, pt->id, t->active ? GOODIX_MOVE : GOODIX_DOWN};
        t->id = pt->id;
        t->active = 1;
        t->x = x;
        t->y = y;
        return 1;
    }
    if (!t->active)
        return 0;
    *out = (struct goodix_event){t->x, t->y, t->id, GOODIX_UP};
    t->active = 0;
    t->wait_empty = frame.count != 0;
    return 1;
}

int cybert_goodix_timed_event(struct goodix_timed_tracker *t, const uint8_t *pkt,
                              size_t len, uint32_t now, struct goodix_event *out)
{
    if (!t || !out)
        return -1;
    /* Decode first so corrupt or unrelated traffic cannot postpone recovery. */
    struct goodix_touch_frame frame;
    if (cybert_goodix_parse_frame(pkt, len, &frame))
        return -1;
    int result = cybert_goodix_event(&t->touch, pkt, len, out);
    if (result >= 0 && (pkt[0] & 0x80u))
        t->last_touch_ms = now;
    return result;
}

int cybert_goodix_timeout(struct goodix_timed_tracker *t, uint32_t now,
                          uint32_t timeout, struct goodix_event *out)
{
    if (!t || !out || !timeout || timeout > INT32_MAX)
        return -1;
    if (!t->touch.active || (uint32_t)(now - t->last_touch_ms) < timeout)
        return 0;
    *out = (struct goodix_event){t->touch.x, t->touch.y, t->touch.id, GOODIX_UP};
    t->touch.active = 0;
    t->touch.wait_empty = 1;
    return 1;
}
