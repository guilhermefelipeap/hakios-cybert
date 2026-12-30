/*
 * mt6897_gpio_mmio.h — Real MMIO GPIO/pinctrl driver for MediaTek MT6897.
 *
 * Uses MediaTek's standard atomic SET (+0x4) / CLR (+0x8) bank registers
 * (stride 0x10 per 32-pin bank for DIR/DOUT/DIN, 0x10 per 8-pin bank for MODE).
 *
 * Register-bank base offsets are parameterized via struct mt6897_gpio_layout:
 * the defaults follow the MT68xx family layout and MUST be cross-checked
 * against pinctrl-mt6897 / live phone readback before hardware use.
 *
 * Built for AArch64 and verified against mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_GPIO_MMIO_H
#define MT6897_GPIO_MMIO_H

#include <stdint.h>
#include "mt6897_gpio.h"

#define MT6897_GPIO_REG_STRIDE 0x10u
#define MT6897_GPIO_REG_SET    0x04u
#define MT6897_GPIO_REG_CLR    0x08u

struct mt6897_gpio_layout {
    uintptr_t base;       /* e.g. 0x10005000 */
    unsigned  num_pins;   /* e.g. 224 */
    uint32_t  dir_off;    /* DIR bank 0 offset */
    uint32_t  dout_off;   /* DOUT bank 0 offset */
    uint32_t  din_off;    /* DIN bank 0 offset */
    uint32_t  mode_off;   /* MODE bank 0 offset (8 pins/reg, 4 bits/pin) */
};

/*
 * MT68xx-family default layout (pending exact MT6897 vendor confirmation).
 */
extern const struct mt6897_gpio_layout mt6897_gpio_default_layout;

int mt6897_gpio_mmio_set_dir(const struct mt6897_gpio_layout *l, unsigned pin,
                             enum mt6897_gpio_dir dir);
int mt6897_gpio_mmio_set_out(const struct mt6897_gpio_layout *l, unsigned pin,
                             int value);
int mt6897_gpio_mmio_get_in(const struct mt6897_gpio_layout *l, unsigned pin);
int mt6897_gpio_mmio_set_mode(const struct mt6897_gpio_layout *l, unsigned pin,
                              unsigned mode);

#endif /* MT6897_GPIO_MMIO_H */
