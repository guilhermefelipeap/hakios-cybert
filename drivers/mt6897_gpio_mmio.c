/*
 * mt6897_gpio_mmio.c — Real MMIO GPIO/pinctrl driver for MediaTek MT6897.
 */
#include "mt6897_gpio_mmio.h"
#include "mt6897_mmio.h"

const struct mt6897_gpio_layout mt6897_gpio_default_layout = {
    .base     = MT6897_GPIO_BASE,
    .num_pins = 224u,
    .dir_off  = 0x0000u,
    .dout_off = 0x0100u,
    .din_off  = 0x0200u,
    .mode_off = 0x0300u,
};

static int layout_valid(const struct mt6897_gpio_layout *l, unsigned pin)
{
    return (l != 0 && l->base != 0 && pin < l->num_pins);
}

int mt6897_gpio_mmio_set_dir(const struct mt6897_gpio_layout *l, unsigned pin,
                             enum mt6897_gpio_dir dir)
{
    if (!layout_valid(l, pin))
        return -1;
    if (dir != MT6897_GPIO_IN && dir != MT6897_GPIO_OUT)
        return -1;

    unsigned bank = pin / 32u;
    unsigned bit  = pin % 32u;
    uintptr_t reg = l->base + l->dir_off + (uintptr_t)bank * MT6897_GPIO_REG_STRIDE;
    uintptr_t op  = (dir == MT6897_GPIO_OUT) ? MT6897_GPIO_REG_SET : MT6897_GPIO_REG_CLR;

    mt6897_mmio_write32(reg + op, 1u << bit);
    mt6897_mmio_barrier();
    return 0;
}

int mt6897_gpio_mmio_set_out(const struct mt6897_gpio_layout *l, unsigned pin,
                             int value)
{
    if (!layout_valid(l, pin))
        return -1;

    unsigned bank = pin / 32u;
    unsigned bit  = pin % 32u;
    uintptr_t reg = l->base + l->dout_off + (uintptr_t)bank * MT6897_GPIO_REG_STRIDE;
    uintptr_t op  = value ? MT6897_GPIO_REG_SET : MT6897_GPIO_REG_CLR;

    mt6897_mmio_write32(reg + op, 1u << bit);
    mt6897_mmio_barrier();
    return 0;
}

int mt6897_gpio_mmio_get_in(const struct mt6897_gpio_layout *l, unsigned pin)
{
    if (!layout_valid(l, pin))
        return -1;

    unsigned bank = pin / 32u;
    unsigned bit  = pin % 32u;
    uintptr_t reg = l->base + l->din_off + (uintptr_t)bank * MT6897_GPIO_REG_STRIDE;
    uint32_t val = mt6897_mmio_read32(reg);

    return (val >> bit) & 1u ? 1 : 0;
}

int mt6897_gpio_mmio_set_mode(const struct mt6897_gpio_layout *l, unsigned pin,
                              unsigned mode)
{
    if (!layout_valid(l, pin) || mode > 7u)
        return -1;

    /* 8 pins per MODE register, 4 bits per pin (3-bit mux mode in bits [2:0]) */
    unsigned bank  = pin / 8u;
    unsigned shift = (pin % 8u) * 4u;
    uintptr_t reg  = l->base + l->mode_off + (uintptr_t)bank * MT6897_GPIO_REG_STRIDE;

    /* Clear 3-bit field atomically, then set requested mode bits */
    mt6897_mmio_write32(reg + MT6897_GPIO_REG_CLR, 0x7u << shift);
    if (mode != 0u)
        mt6897_mmio_write32(reg + MT6897_GPIO_REG_SET, (mode & 0x7u) << shift);
    mt6897_mmio_barrier();
    return 0;
}
