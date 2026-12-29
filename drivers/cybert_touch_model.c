#include "cybert_touch_model.h"
int cybert_touch_model_validate(const struct cybert_touch_point *p){
    if(!p || p->id>9 || p->x>=2712 || p->y>=1220) return -1;
    return 0;
}
