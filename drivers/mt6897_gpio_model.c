#include "mt6897_gpio_model.h"
#include <string.h>
void mt6897_gpio_model_reset(struct mt6897_gpio_model *m){ memset(m,0,sizeof(*m)); }
static int ok(unsigned pin){ return pin < MT6897_GPIO_PINS; }
int mt6897_gpio_model_set_dir(struct mt6897_gpio_model *m, unsigned pin, int dir){
    if(!ok(pin) || (dir!=0 && dir!=1)) return -1;
    m->dir[pin]=(uint8_t)dir; return 0;
}
int mt6897_gpio_model_set(struct mt6897_gpio_model *m, unsigned pin, int value){
    if(!ok(pin) || m->dir[pin]!=1) return -1;
    m->out[pin]= value?1:0; return 0;
}
int mt6897_gpio_model_get(struct mt6897_gpio_model *m, unsigned pin){
    if(!ok(pin)) return -1;
    return m->dir[pin]==1 ? m->out[pin] : m->in[pin];
}
int mt6897_gpio_model_set_mode(struct mt6897_gpio_model *m, unsigned pin, unsigned mode){
    if(!ok(pin) || mode>7) return -1;
    m->mode[pin]=(uint8_t)mode; return 0;
}
