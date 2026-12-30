/*
 * cybert_touch_bringup.c — Power/reset sequencing and multi-source probe.
 */
#include "cybert_touch_bringup.h"
#include "mt6897_timer.h"

int cybert_touch_power_reset(const struct mt6897_gpio_layout *gpio)
{
    if (!gpio)
        return -1;

    /* 1. Configure IRQ as input, RESET and VDD as outputs */
    if (mt6897_gpio_mmio_set_mode(gpio, CYBERT_TOUCH_IRQ_GPIO, 0u) != 0)
        return -1;
    if (mt6897_gpio_mmio_set_dir(gpio, CYBERT_TOUCH_IRQ_GPIO, MT6897_GPIO_IN) != 0)
        return -1;

    if (mt6897_gpio_mmio_set_mode(gpio, CYBERT_TOUCH_RESET_GPIO, 0u) != 0)
        return -1;
    if (mt6897_gpio_mmio_set_dir(gpio, CYBERT_TOUCH_RESET_GPIO, MT6897_GPIO_OUT) != 0)
        return -1;
    if (mt6897_gpio_mmio_set_out(gpio, CYBERT_TOUCH_RESET_GPIO, 0) != 0)
        return -1;

    if (mt6897_gpio_mmio_set_mode(gpio, CYBERT_TOUCH_VDD_GPIO, 0u) != 0)
        return -1;
    if (mt6897_gpio_mmio_set_dir(gpio, CYBERT_TOUCH_VDD_GPIO, MT6897_GPIO_OUT) != 0)
        return -1;
    if (mt6897_gpio_mmio_set_out(gpio, CYBERT_TOUCH_VDD_GPIO, 1) != 0)
        return -1;

    /* 2. Wait 10 ms for VDD rail to settle while holding reset low */
    mt6897_delay_us(10000ULL);

    /* 3. Release reset high and wait 50 ms for touch IC firmware boot */
    if (mt6897_gpio_mmio_set_out(gpio, CYBERT_TOUCH_RESET_GPIO, 1) != 0)
        return -1;
    mt6897_delay_us(50000ULL);

    return 0;
}

enum cybert_touch_variant cybert_touch_detect(const struct cybert_touch_bus_ops *bus)
{
    if (!bus)
        return CYBERT_TOUCH_UNKNOWN;

    /* Try Goodix GT9916S over SPI first ("9916" ASCII product ID) */
    if (bus->spi_read) {
        uint8_t pid[4] = {0, 0, 0, 0};
        if (bus->spi_read(bus->ctx, GOODIX_GT9916S_PID_REG, pid, sizeof(pid)) == 0) {
            if (pid[0] == '9' && pid[1] == '9' && pid[2] == '1' && pid[3] == '6')
                return CYBERT_TOUCH_GOODIX_GT9916S;
        }
    }

    /* Fall back to FocalTech over I2C (non-zero, non-0xff chip ID at 0xA3) */
    if (bus->i2c_read) {
        uint8_t cid = 0;
        if (bus->i2c_read(bus->ctx, FOCALTECH_REG_CHIP_ID, &cid, 1u) == 0) {
            if (cid != 0x00u && cid != 0xffu)
                return CYBERT_TOUCH_FOCALTECH;
        }
    }

    return CYBERT_TOUCH_UNKNOWN;
}
