/*
 * Host unit tests for cybert_touch_bringup.c (mock GPIO MMIO + mock timer + mock SPI/I2C).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../cybert_touch_bringup.h"
#include "../mt6897_mmio.h"

static size_t g_mmio_writes;
static uint64_t g_mock_ticks;

uint32_t mt6897_mmio_read32(uintptr_t addr) { (void)addr; return 0; }
void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    (void)addr;
    (void)val;
    g_mmio_writes++;
}

uint64_t mt6897_timer_mock_freq(void) { return 13000000ULL; }
uint64_t mt6897_timer_mock_ticks(void)
{
    g_mock_ticks += 130000ULL; /* +10 ms per read */
    return g_mock_ticks;
}

static int mock_spi_goodix(void *ctx, uint32_t reg, uint8_t *buf, size_t len)
{
    (void)ctx;
    if (reg == GOODIX_GT9916S_PID_REG && len == 4u) {
        memcpy(buf, "9916", 4u);
        return 0;
    }
    return -1;
}

static int mock_spi_none(void *ctx, uint32_t reg, uint8_t *buf, size_t len)
{
    (void)ctx; (void)reg; (void)buf; (void)len;
    return -1;
}

static int mock_i2c_focaltech(void *ctx, uint8_t reg, uint8_t *buf, size_t len)
{
    (void)ctx;
    if (reg == FOCALTECH_REG_CHIP_ID && len == 1u) {
        buf[0] = 0x54u; /* Typical FocalTech chip ID */
        return 0;
    }
    return -1;
}

int main(void)
{
    /* Power/reset sequence writes GPIO 9/60/183 and waits 10 ms + 50 ms */
    g_mmio_writes = 0;
    g_mock_ticks = 0;
    assert(cybert_touch_power_reset(&mt6897_gpio_default_layout) == 0);
    assert(g_mmio_writes >= 9u);
    assert(g_mock_ticks >= 780000ULL); /* >= 60 ms at 13 MHz */

    /* Detect Goodix GT9916S over SPI */
    struct cybert_touch_bus_ops goodix_bus = {
        .ctx = 0, .spi_read = mock_spi_goodix, .i2c_read = mock_i2c_focaltech
    };
    assert(cybert_touch_detect(&goodix_bus) == CYBERT_TOUCH_GOODIX_GT9916S);

    /* Fall back to FocalTech over I2C when SPI fails */
    struct cybert_touch_bus_ops ft_bus = {
        .ctx = 0, .spi_read = mock_spi_none, .i2c_read = mock_i2c_focaltech
    };
    assert(cybert_touch_detect(&ft_bus) == CYBERT_TOUCH_FOCALTECH);

    /* Neither present -> UNKNOWN */
    struct cybert_touch_bus_ops empty_bus = { .ctx = 0, .spi_read = mock_spi_none, .i2c_read = 0 };
    assert(cybert_touch_detect(&empty_bus) == CYBERT_TOUCH_UNKNOWN);

    printf("cybert_touch_bringup host tests OK\n");
    return 0;
}
