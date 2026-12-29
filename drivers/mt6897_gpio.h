/*
 * MT6897 pinctrl/GPIO skeleton for cybert.
 *
 * Bases from the vendor device tree (mt6897.dts, cybert-modules):
 *   gpio    0x10005000, size 0x1000  (mediatek,gpio)
 *   pinctrl 0x10005000 + 0x11b20000  (mediatek,mt6897-pinctrl)
 *
 * First users: touch IRQ GPIO 9, touch reset GPIO 60,
 * touch VDD GPIO 183 (docs/CYBERT-WIRING.md).
 *
 * NOT RUN ON A PHONE. Register offsets inside the blocks are
 * still TODO: fill from the mt6897 pinctrl source and prove
 * against a workbench model before any boot relies on this.
 * Family layout (mainline mt6895/mt6878, 2026-12-29): mode,
 * dir, di and do registers are contiguous PIN_FIELD ranges;
 * exact mt6897 offsets not yet confirmed from a source.
 */
#ifndef MT6897_GPIO_H
#define MT6897_GPIO_H

#include <stdint.h>

#define MT6897_GPIO_BASE     0x10005000u
#define MT6897_GPIO_SIZE     0x1000u
#define MT6897_PINCTRL_BASE2 0x11b20000u

/* cybert wiring (vendor DT) */
#define CYBERT_TOUCH_IRQ_GPIO   9
#define CYBERT_TOUCH_RESET_GPIO 60
#define CYBERT_TOUCH_VDD_GPIO   183

enum mt6897_gpio_dir { MT6897_GPIO_IN = 0, MT6897_GPIO_OUT = 1 };

/* Implemented in mt6897_gpio.c once offsets are confirmed. */
int  mt6897_gpio_set_dir(unsigned pin, enum mt6897_gpio_dir dir);
int  mt6897_gpio_set(unsigned pin, int value);
int  mt6897_gpio_get(unsigned pin);
int  mt6897_pin_set_mode(unsigned pin, unsigned mode);

#endif
