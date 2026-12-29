/* Host-side register model for testing the GPIO logic
 * without hardware. NOT RUN ON A PHONE. */
#ifndef MT6897_GPIO_MODEL_H
#define MT6897_GPIO_MODEL_H
#include <stdint.h>
#define MT6897_GPIO_PINS 256
struct mt6897_gpio_model {
    uint8_t dir[MT6897_GPIO_PINS];
    uint8_t out[MT6897_GPIO_PINS];
    uint8_t in[MT6897_GPIO_PINS];
    uint8_t mode[MT6897_GPIO_PINS];
};
void mt6897_gpio_model_reset(struct mt6897_gpio_model *m);
int mt6897_gpio_model_set_dir(struct mt6897_gpio_model *m, unsigned pin, int dir);
int mt6897_gpio_model_set(struct mt6897_gpio_model *m, unsigned pin, int value);
int mt6897_gpio_model_get(struct mt6897_gpio_model *m, unsigned pin);
int mt6897_gpio_model_set_mode(struct mt6897_gpio_model *m, unsigned pin, unsigned mode);
#endif
