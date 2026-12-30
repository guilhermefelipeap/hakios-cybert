/*
 * fb_console.h — Minimal 8x8 scaled XRGB8888 framebuffer text renderer.
 * Zero libc dependencies; safe on both host tests and bare-metal AArch64.
 */
#ifndef FB_CONSOLE_H
#define FB_CONSOLE_H

#include <stdint.h>
#include <stddef.h>

struct fb_console {
    uint32_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t stride_px;
    uint32_t scale;
    uint32_t fg_color;
    uint32_t bg_color;
    uint32_t margin_x;
    uint32_t margin_y;
    uint32_t cursor_x;
    uint32_t cursor_y;
};

int fb_console_init(struct fb_console *fb, void *base, uint32_t width,
                    uint32_t height, uint32_t stride_bytes, uint32_t scale);
void fb_console_clear(struct fb_console *fb);
void fb_console_fill_rect(struct fb_console *fb, uint32_t x, uint32_t y,
                          uint32_t w, uint32_t h, uint32_t color);
void fb_console_puts(struct fb_console *fb, const char *s);

#endif
