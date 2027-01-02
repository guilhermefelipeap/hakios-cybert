/* Synthetic Berlin-D packets for the temporary QEMU diagnostic root only.
 * Feed the guest's virtio pointer through the same decoder as the host tests. */
#include "cybert_goodix_events.h"

static int goodix_simulate(struct goodix_tracker *tracker, struct panel_event *e)
{
    if (e->type >= 4)
        return 1; /* buttons bypass the touch decoder */
    if (!e->type || e->finger || e->x > 65535 || e->y > 65535)
        return 0;
    uint8_t pkt[18] = {0x80};
    if (e->type != 3) {
        unsigned x = (e->x * GOODIX_PANEL_MAX_X + 32767u) / 65535u;
        unsigned y = (e->y * GOODIX_PANEL_MAX_Y + 32767u) / 65535u;
        pkt[2] = 1;
        pkt[8] = 0x70; /* exercise a nonzero finger ID */
        pkt[10] = x;
        pkt[11] = x >> 8;
        pkt[12] = y;
        pkt[13] = y >> 8;
        unsigned sum = 0;
        for (unsigned i = 8; i < 16; ++i)
            sum += pkt[i];
        pkt[16] = sum;
        pkt[17] = sum >> 8;
    }
    pkt[6] = pkt[0] + pkt[2];
    struct goodix_event out;
    if (cybert_goodix_event(tracker, pkt, pkt[2] ? sizeof(pkt) : 8, &out) != 1 || out.id != 7)
        return 0;
    e->type = out.action;
    e->x = out.x;
    e->y = out.y;
    return 1;
}
