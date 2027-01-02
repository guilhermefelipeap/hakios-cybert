/* QEMU virt only. Use roughly 75% of the Cybert panel and padded pitch. */
#ifndef CYBERT_QEMU_RAMFB_H
#define CYBERT_QEMU_RAMFB_H
#include "handoff.h"

static int qemu_ramfb_init(struct cybert_handoff_fb *fb)
{
    volatile uint8_t *data = (volatile uint8_t *)0x09020000ULL;
    *(volatile uint16_t *)(data + 8) = __builtin_bswap16(0x19);
    uint32_t count = 0;
    for (unsigned i = 0; i < 4; ++i)
        count = (count << 8) | *data;
    for (unsigned i = 0; i < count && i < 256; ++i) {
        uint8_t entry[64];
        for (unsigned j = 0; j < sizeof(entry); ++j)
            entry[j] = *data;
        const char name[] = "etc/ramfb";
        unsigned j = 0;
        while (j < sizeof(name) && entry[8+j] == name[j])
            ++j;
        if (j != sizeof(name))
            continue;
        /* Inside the reserved low area, between QEMU's FDT and the PE image. */
        const uint64_t pa = 0x4c000000ULL;
        enum { W = 916, H = 2034, PITCH = 936 * 4 };
        struct {
            uint64_t addr;
            uint32_t format, flags, width, height, stride;
        } __attribute__((packed)) cfg = {
            __builtin_bswap64(pa), __builtin_bswap32(0x34325258), 0,
            __builtin_bswap32(W), __builtin_bswap32(H), __builtin_bswap32(PITCH)
        };
        uint32_t selector = ((uint32_t)entry[4] << 8) | entry[5];
        volatile struct {
            uint32_t control, length;
            uint64_t ptr;
        } dma = { __builtin_bswap32((selector << 16) | 0x18),
                  __builtin_bswap32(sizeof(cfg)), __builtin_bswap64((uintptr_t)&cfg) };
        __asm__ volatile("dsb sy" ::: "memory");
        *(volatile uint64_t *)(data + 16) = __builtin_bswap64((uintptr_t)&dma);
        __asm__ volatile("dsb sy" ::: "memory");
        if (dma.control)
            return -1;
        fb->phys_base = pa;
        fb->size = PITCH * H;
        fb->width = W;
        fb->height = H;
        fb->stride_bytes = PITCH;
        fb->pixel_format = 1;
        return 0;
    }
    return -1;
}
#endif
