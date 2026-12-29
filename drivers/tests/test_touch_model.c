#include "../cybert_touch_model.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct cybert_touch_point p={0,1356,610,1};
    assert(cybert_touch_model_validate(&p)==0);
    p.x=2712; assert(cybert_touch_model_validate(&p)==-1);
    p.x=0; p.id=10; assert(cybert_touch_model_validate(&p)==-1);
    printf("touch model: all tests passed\n");
    return 0;
}
