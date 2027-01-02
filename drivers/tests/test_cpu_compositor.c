#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../cybert_cpu_compositor.h"
#include "../cybert_presenter.h"

static void pixels_and_clipping(void)
{
    uint8_t dst_mem[3 * 16];
    uint8_t src_mem[2 * 12] = {100, 200, 40, 128, 7, 8, 9, 255, 0, 0, 0, 0,
                              1, 2, 3, 0, 90, 100, 110, 255, 0, 0, 0, 0};
    struct cybert_cpu_image dst = {dst_mem, sizeof(dst_mem), 3, 3, 16};
    struct cybert_cpu_image src = {src_mem, sizeof(src_mem), 2, 2, 12};
    memset(dst_mem, 0xA5, sizeof(dst_mem));
    assert(cybert_cpu_clear(&dst, 20, 40, 60) == 0);
    assert(cybert_cpu_blend(&dst, &src, 1, 1) == 0);
    const uint8_t expected[] = {60, 120, 50, 255, 7, 8, 9, 255};
    assert(memcmp(dst_mem + 20, expected, sizeof(expected)) == 0);
    assert(dst_mem[36] == 20 && dst_mem[40] == 90 && dst_mem[43] == 255);
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned j = 12; j < 16; ++j) assert(dst_mem[i * 16 + j] == 0xA5);
    assert(cybert_cpu_clear(&dst, 20, 40, 60) == 0);
    assert(cybert_cpu_blend(&dst, &src, -1, -1) == 0);
    assert(dst_mem[0] == 90 && dst_mem[1] == 100 && dst_mem[2] == 110 && dst_mem[3] == 255);
    assert(dst_mem[4] == 20 && dst_mem[16] == 20);
    uint8_t saved[sizeof(dst_mem)];
    memcpy(saved, dst_mem, sizeof(saved));
    assert(cybert_cpu_blend(&dst, &src, INT32_MIN, INT32_MAX) == 0);
    assert(cybert_cpu_blend(&dst, &dst, 0, 0) == -1);
    struct cybert_cpu_image broken = src;
    broken.bytes--;
    assert(cybert_cpu_blend(&dst, &broken, 0, 0) == -1);
    broken = dst; broken.pitch = 11;
    assert(cybert_cpu_clear(&broken, 0, 0, 0) == -1);
    assert(memcmp(saved, dst_mem, sizeof(saved)) == 0);
}

static void cybert_frame_ownership(void)
{
    struct cybert_surface a = {0x80000000, 4992u * 2712u, 1220, 2712, 4992};
    struct cybert_surface b = a;
    b.address += 0x1000000;
    struct cybert_presenter p;
    assert(cybert_presenter_init(&p, &a, &b) == 0);
    size_t size = (size_t)a.bytes;
    uint8_t *mem[2] = {malloc(size), malloc(size)};
    assert(mem[0] && mem[1]);
    memset(mem[0], 0x39, size);
    memset(mem[1], 0xA5, size);
    unsigned back;
    assert(cybert_presenter_begin(&p, 1, 0, &back) == 0 && back == 1);
    struct cybert_cpu_image dst = {mem[back], size, a.width, a.height, a.pitch};
    uint8_t pixel[] = {5, 100, 240, 255};
    struct cybert_cpu_image overlay = {pixel, sizeof(pixel), 1, 1, 4};
    assert(cybert_cpu_clear(&dst, 10, 20, 30) == 0);
    assert(cybert_cpu_blend(&dst, &overlay, 1219, 2711) == 0);
    assert(memcmp(mem[back] + 2711u * 4992u + 1219u * 4u, pixel, 4) == 0);
    assert(mem[back][size - 1] == 0xA5);
    for (size_t i = 0; i < size; ++i) assert(mem[0][i] == 0x39);
    assert(cybert_presenter_composed(&p, 1, 1) == 0);
    assert(cybert_presenter_request(&p, 1, 2) == 0);
    assert(p.presented == 0 && p.front == 0);
    assert(cybert_presenter_begin(&p, 2, 3, &back) == -1);
    /* Synthetic completion only: never equate this with hardware scanout. */
    assert(cybert_presenter_confirm(&p, 1, 4, b.address) == 0 && p.front == 1);
    free(mem[0]); free(mem[1]);
}

int main(void)
{
    pixels_and_clipping();
    cybert_frame_ownership();
    puts("Cybert CPU compositor: BGRA blend + clipping + padded 1220x2712 back buffer OK");
    return 0;
}
