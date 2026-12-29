#include "../cybert_display_model.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct cybert_display_model m; cybert_display_model_reset(&m);
    unsigned w,h;
    cybert_display_model_render_size(&m,&w,&h);
    assert(w==2712 && h==1220);
    assert(cybert_display_model_set_scale(&m,50)==0);
    cybert_display_model_render_size(&m,&w,&h);
    assert(w==1356 && h==610);
    assert(cybert_display_model_set_scale(&m,10)==-1);
    assert(cybert_backlight_model_set(&m,80)==0);
    assert(cybert_backlight_model_set(&m,101)==-1);
    assert(cybert_display_model_flip(&m)==0 && m.flips==1);
    printf("display model: all tests passed\n");
    return 0;
}
