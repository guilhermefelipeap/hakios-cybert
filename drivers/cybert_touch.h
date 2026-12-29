/*
 * cybert touch skeleton. Chip follows panel: Goodix GT9916S
 * (CSOT) or FocalTech (Tianma); IRQ GPIO 9, reset GPIO 60,
 * VDD GPIO 183. Chip protocols exist upstream (goodix.c
 * GT9916 Berlin-D, ft5x06.c FocalTech); the MediaTek bus
 * layer (SPI/I2C + pinctrl + PMIC supplies) is new here.
 * Exact bus instance still TODO from live DT.
 * NOT RUN ON A PHONE.
 */
#ifndef CYBERT_TOUCH_H
#define CYBERT_TOUCH_H
#include <stdint.h>
enum cybert_touch_chip { CYBERT_TOUCH_UNKNOWN = 0,
                         CYBERT_TOUCH_GOODIX_GT9916S,
                         CYBERT_TOUCH_FOCALTECH };
struct cybert_touch_report { uint16_t x, y; uint8_t id, down; };
int cybert_touch_probe(enum cybert_touch_chip *chip);
int cybert_touch_poll(struct cybert_touch_report *out, unsigned max);
#endif
