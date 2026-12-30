/*
 * cybert_touch_bringup.h — Power/reset sequencing and multi-source touch
 * detection for Motorola Edge 60 Pro (cybert).
 *
 * Confirmed wiring from exact-build dtbo.img & vendor DT (docs/CYBERT-WIRING.md):
 *   - CSOT NT37706 panel  -> Goodix GT9916S over SPI (goodix_ts_spi)
 *   - Tianma VT D6126A    -> FocalTech over I2C
 *   - Shared GPIOs: IRQ = GPIO 9, RESET = GPIO 60, VDD = GPIO 183
 *
 * Composes mt6897_gpio_mmio + mt6897_timer; bus transport (SPI/I2C) is
 * injected via callbacks so protocol probing is testable off-device and
 * portable to HakiOS's upstream goodix.c / ft5x06.c drivers.
 *
 * Cross-compiled for AArch64 and verified with host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef CYBERT_TOUCH_BRINGUP_H
#define CYBERT_TOUCH_BRINGUP_H

#include <stdint.h>
#include <stddef.h>
#include "mt6897_gpio_mmio.h"

enum cybert_touch_variant {
    CYBERT_TOUCH_UNKNOWN = 0,
    CYBERT_TOUCH_GOODIX_GT9916S = 1,
    CYBERT_TOUCH_FOCALTECH = 2,
};

struct cybert_touch_bus_ops {
    void *ctx;
    /* SPI read for Goodix GT9916S (Berlin-D) register space; returns 0 on OK */
    int (*spi_read)(void *ctx, uint32_t reg_addr, uint8_t *buf, size_t len);
    /* I2C read for FocalTech 8-bit register space; returns 0 on OK */
    int (*i2c_read)(void *ctx, uint8_t reg_addr, uint8_t *buf, size_t len);
};

/* Goodix Berlin-D (GT9916S) product-ID register & FocalTech chip-ID reg */
#define GOODIX_GT9916S_PID_REG  0x10018u
#define FOCALTECH_REG_CHIP_ID   0xa3u

/* Execute GPIO 183 (VDD) + GPIO 60 (RESET) + GPIO 9 (IRQ) bring-up sequence */
int cybert_touch_power_reset(const struct mt6897_gpio_layout *gpio);

/* Probe SPI (Goodix GT9916S) then I2C (FocalTech) to identify unit variant */
enum cybert_touch_variant cybert_touch_detect(const struct cybert_touch_bus_ops *bus);

#endif /* CYBERT_TOUCH_BRINGUP_H */
