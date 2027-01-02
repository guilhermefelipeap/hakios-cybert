#ifndef CYBERT_CPU_COMPOSITOR_H
#define CYBERT_CPU_COMPOSITOR_H
#include <stddef.h>
#include <stdint.h>

/* CPU-accessible memory, not an MMIO or DMA address. Pixels are byte-ordered
 * BGRA8888. Source is straight alpha; destination is opaque BGRA. The caller
 * owns the destination (never the currently scanned front buffer). */
struct cybert_cpu_image {
    uint8_t *pixels;
    size_t bytes;
    uint32_t width, height, pitch;
};
int cybert_cpu_clear(const struct cybert_cpu_image *dst, uint8_t b, uint8_t g, uint8_t r);
/* Source-over, clipped to destination. Reject overlapping allocations or
 * invalid geometry before writing. Padding is untouched. */
int cybert_cpu_blend(const struct cybert_cpu_image *dst, const struct cybert_cpu_image *src,
                     int32_t x, int32_t y);
#endif
