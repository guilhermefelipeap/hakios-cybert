/* Host-side touch report model. Panel coords 2712x1220.
 * NOT RUN ON A PHONE. */
#ifndef CYBERT_TOUCH_MODEL_H
#define CYBERT_TOUCH_MODEL_H
#include <stdint.h>
struct cybert_touch_point { unsigned id, x, y; int down; };
int cybert_touch_model_validate(const struct cybert_touch_point *p);
#endif
