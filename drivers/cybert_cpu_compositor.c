#include "cybert_cpu_compositor.h"

static int valid(const struct cybert_cpu_image *im)
{
    return im && im->pixels && im->width && im->height &&
        (uint64_t)im->width * 4u <= im->pitch &&
        (uint64_t)im->height * im->pitch <= im->bytes &&
        im->bytes <= UINTPTR_MAX - (uintptr_t)im->pixels;
}

int cybert_cpu_clear(const struct cybert_cpu_image *dst, uint8_t b, uint8_t g, uint8_t r)
{
    if (!valid(dst)) return -1;
    for (uint32_t y = 0; y < dst->height; ++y) {
        uint8_t *p = dst->pixels + (size_t)y * dst->pitch;
        for (uint32_t x = 0; x < dst->width; ++x, p += 4) {
            p[0] = b; p[1] = g; p[2] = r; p[3] = 255;
        }
    }
    return 0;
}

int cybert_cpu_blend(const struct cybert_cpu_image *dst, const struct cybert_cpu_image *src,
                     int32_t x, int32_t y)
{
    if (!valid(dst) || !valid(src)) return -1;
    uintptr_t d = (uintptr_t)dst->pixels, s = (uintptr_t)src->pixels;
    if (d < s + src->bytes && s < d + dst->bytes) return -1;

    /* 64-bit clipping avoids overflow even for INT32_MIN offsets. */
    int64_t left = x < 0 ? 0 : x, top = y < 0 ? 0 : y;
    int64_t right = (int64_t)x + src->width, bottom = (int64_t)y + src->height;
    if (right > dst->width) right = dst->width;
    if (bottom > dst->height) bottom = dst->height;
    if (left >= right || top >= bottom) return 0;

    for (int64_t dy = top; dy < bottom; ++dy) {
        uint8_t *out = dst->pixels + (size_t)dy * dst->pitch + (size_t)left * 4;
        const uint8_t *in = src->pixels + (size_t)(dy - y) * src->pitch + (size_t)(left - x) * 4;
        for (int64_t dx = left; dx < right; ++dx, in += 4, out += 4) {
            unsigned a = in[3];
            if (!a) continue;
            for (unsigned c = 0; c < 3; ++c)
                out[c] = (uint8_t)((in[c] * a + out[c] * (255u - a) + 127u) / 255u);
            out[3] = 255;
        }
    }
    return 0;
}
