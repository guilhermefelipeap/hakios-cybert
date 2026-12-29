/* Host-side framebuffer model: 2712x1220 panel, render
 * scale for fluency (S9+ lesson), backlight percent.
 * NOT RUN ON A PHONE. */
#ifndef CYBERT_DISPLAY_MODEL_H
#define CYBERT_DISPLAY_MODEL_H
#include <stdint.h>
#define CYBERT_PANEL_W 2712
#define CYBERT_PANEL_H 1220
struct cybert_display_model { unsigned scale_percent; unsigned backlight; unsigned flips; };
void cybert_display_model_reset(struct cybert_display_model *m);
int cybert_display_model_set_scale(struct cybert_display_model *m, unsigned percent);
void cybert_display_model_render_size(struct cybert_display_model *m, unsigned *w, unsigned *h);
int cybert_display_model_flip(struct cybert_display_model *m);
int cybert_backlight_model_set(struct cybert_display_model *m, unsigned percent);
#endif
