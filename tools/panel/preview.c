#include "panel.h"

static uint32_t pixels[2436][1125];
static struct panel preview;

uint32_t *frame(unsigned type, unsigned x, unsigned y)
{
    if (!type) {
        fb_console_init(&preview.fb, pixels, 1125, 2436, 4500, 1);
        preview.cores = 4;
        preview.memory = 3263ull << 20;
    } else if (!panel_handle(&preview, (struct panel_event){0, type, type == 4 ? 4u : 0u, x, y})) {
        return NULL;
    }
    panel_render(&preview);
    /* Convert XRGB to the byte order expected by ImageData. */
    for (unsigned row = 0; row < 2436; ++row) {
        for (unsigned col = 0; col < 1125; ++col) {
            uint32_t c = pixels[row][col];
            pixels[row][col] = (c & 0xff00ff00) | ((c & 255) << 16) | ((c >> 16) & 255);
        }
    }
    return &pixels[0][0];
}
