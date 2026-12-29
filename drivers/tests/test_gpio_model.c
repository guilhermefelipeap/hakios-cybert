#include "../mt6897_gpio_model.h"
#include "../mt6897_gpio.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    struct mt6897_gpio_model m; mt6897_gpio_model_reset(&m);
    /* touch reset pin as output, pulse it */
    assert(mt6897_gpio_model_set_dir(&m, CYBERT_TOUCH_RESET_GPIO, 1)==0);
    assert(mt6897_gpio_model_set(&m, CYBERT_TOUCH_RESET_GPIO, 0)==0);
    assert(mt6897_gpio_model_get(&m, CYBERT_TOUCH_RESET_GPIO)==0);
    assert(mt6897_gpio_model_set(&m, CYBERT_TOUCH_RESET_GPIO, 1)==0);
    assert(mt6897_gpio_model_get(&m, CYBERT_TOUCH_RESET_GPIO)==1);
    /* touch IRQ pin as input */
    assert(mt6897_gpio_model_set_dir(&m, CYBERT_TOUCH_IRQ_GPIO, 0)==0);
    m.in[CYBERT_TOUCH_IRQ_GPIO]=1;
    assert(mt6897_gpio_model_get(&m, CYBERT_TOUCH_IRQ_GPIO)==1);
    /* writing an input pin must fail */
    assert(mt6897_gpio_model_set(&m, CYBERT_TOUCH_IRQ_GPIO, 1)==-1);
    /* out-of-range pin and mode must fail */
    assert(mt6897_gpio_model_set_dir(&m, 999, 1)==-1);
    assert(mt6897_gpio_model_set_mode(&m, CYBERT_TOUCH_VDD_GPIO, 9)==-1);
    assert(mt6897_gpio_model_set_mode(&m, CYBERT_TOUCH_VDD_GPIO, 0)==0);
    printf("gpio model: all tests passed\n");
    return 0;
}
