#ifndef CYBERT_GUEST_COMPOSITOR_H
#define CYBERT_GUEST_COMPOSITOR_H
#include "cybert_cpu_compositor.h"

/* The fixture uses a newly allocated guest IOSurface for each draw.
 * No attempt is made to reuse a surface before hardware scanout. */
static int guest_composite(uint8_t *base, uint32_t w, uint32_t h, uint32_t pitch, int pattern_b)
{
    static uint8_t layer[256u * 256u * 4u];
    struct cybert_cpu_image dst = {base, (size_t)pitch * h, w, h, pitch};
    struct cybert_cpu_image src = {layer, sizeof(layer), 256, 256, 1024};
    for (size_t i = 0; i < sizeof(layer); i += 4) {
        layer[i] = 0;
        layer[i + 1] = 0;
        layer[i + 2] = 200;
        layer[i + 3] = 128;
    }
    if (cybert_cpu_clear(&dst, pattern_b ? 0 : 200, pattern_b ? 200 : 0, 0)) return -1;
    return cybert_cpu_blend(&dst, &src, (int32_t)(w / 2) - 128, (int32_t)(h / 2) - 128);
}
#endif
