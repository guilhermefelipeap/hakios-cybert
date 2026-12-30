/*
 * Host mock-MMIO unit tests for mt6897_gpio_mmio.c.
 * Exercises cybert's real touch pins: IRQ GPIO 9, reset GPIO 60, VDD GPIO 183.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_gpio_mmio.h"
#include "../mt6897_mmio.h"

struct mmio_op {
    uintptr_t addr;
    uint32_t  val;
};

static struct mmio_op g_writes[32];
static size_t g_nwrites;
static uint32_t g_din_bank0 = (1u << CYBERT_TOUCH_IRQ_GPIO);

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MT6897_GPIO_BASE + mt6897_gpio_default_layout.din_off)
        return g_din_bank0;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    assert(g_nwrites < 32);
    g_writes[g_nwrites].addr = addr;
    g_writes[g_nwrites].val  = val;
    g_nwrites++;
}

int main(void)
{
    const struct mt6897_gpio_layout *l = &mt6897_gpio_default_layout;

    /* Bounds checks */
    assert(mt6897_gpio_mmio_set_dir(l, 224, MT6897_GPIO_OUT) == -1);
    assert(mt6897_gpio_mmio_set_mode(l, CYBERT_TOUCH_RESET_GPIO, 8) == -1);
    assert(mt6897_gpio_mmio_get_in(0, 0) == -1);

    /* Touch reset GPIO 60 -> bank 1 (60/32=1), bit 28 (60%32=28) */
    g_nwrites = 0;
    assert(mt6897_gpio_mmio_set_dir(l, CYBERT_TOUCH_RESET_GPIO, MT6897_GPIO_OUT) == 0);
    assert(g_nwrites == 1);
    assert(g_writes[0].addr == MT6897_GPIO_BASE + l->dir_off + 0x10u + MT6897_GPIO_REG_SET);
    assert(g_writes[0].val  == (1u << 28));

    /* Drive touch VDD GPIO 183 high -> bank 5 (183/32=5), bit 23 (183%32=23) */
    g_nwrites = 0;
    assert(mt6897_gpio_mmio_set_out(l, CYBERT_TOUCH_VDD_GPIO, 1) == 0);
    assert(g_nwrites == 1);
    assert(g_writes[0].addr == MT6897_GPIO_BASE + l->dout_off + 5u * 0x10u + MT6897_GPIO_REG_SET);
    assert(g_writes[0].val  == (1u << 23));

    /* Drive touch reset GPIO 60 low -> CLR register */
    g_nwrites = 0;
    assert(mt6897_gpio_mmio_set_out(l, CYBERT_TOUCH_RESET_GPIO, 0) == 0);
    assert(g_nwrites == 1);
    assert(g_writes[0].addr == MT6897_GPIO_BASE + l->dout_off + 0x10u + MT6897_GPIO_REG_CLR);
    assert(g_writes[0].val  == (1u << 28));

    /* Read touch IRQ GPIO 9 (bank 0, bit 9) */
    assert(mt6897_gpio_mmio_get_in(l, CYBERT_TOUCH_IRQ_GPIO) == 1);
    assert(mt6897_gpio_mmio_get_in(l, 8) == 0);

    /* Set mode 2 on GPIO 9 -> bank 1 (9/8=1), shift 4 ((9%8)*4=4) */
    g_nwrites = 0;
    assert(mt6897_gpio_mmio_set_mode(l, CYBERT_TOUCH_IRQ_GPIO, 2) == 0);
    assert(g_nwrites == 2);
    assert(g_writes[0].addr == MT6897_GPIO_BASE + l->mode_off + 0x10u + MT6897_GPIO_REG_CLR);
    assert(g_writes[0].val  == (0x7u << 4));
    assert(g_writes[1].addr == MT6897_GPIO_BASE + l->mode_off + 0x10u + MT6897_GPIO_REG_SET);
    assert(g_writes[1].val  == (0x2u << 4));

    printf("mt6897_gpio_mmio MMIO mock tests OK\n");
    return 0;
}
