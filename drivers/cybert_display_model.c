#include "cybert_display_model.h"
#include <string.h>
void cybert_display_model_reset(struct cybert_display_model *m){ memset(m,0,sizeof(*m)); m->scale_percent=100; }
int cybert_display_model_set_scale(struct cybert_display_model *m, unsigned percent){
    if(percent<25 || percent>100) return -1;
    m->scale_percent=percent; return 0;
}
void cybert_display_model_render_size(struct cybert_display_model *m, unsigned *w, unsigned *h){
    *w = CYBERT_PANEL_W * m->scale_percent / 100;
    *h = CYBERT_PANEL_H * m->scale_percent / 100;
}
int cybert_display_model_flip(struct cybert_display_model *m){ m->flips++; return 0; }
int cybert_backlight_model_set(struct cybert_display_model *m, unsigned percent){
    if(percent>100) return -1;
    m->backlight=percent; return 0;
}
