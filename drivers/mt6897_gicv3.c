/*
 * mt6897_gicv3.c — Real MMIO ARM GICv3 distributor/redistributor driver.
 */
#include "mt6897_gicv3.h"
#include "mt6897_mmio.h"

static int wait_gicd_rwp(uintptr_t gicd_base, unsigned poll_limit)
{
    for (unsigned i = 0; i < poll_limit; i++) {
        if ((mt6897_mmio_read32(gicd_base + GICD_CTLR) & GICD_CTLR_RWP) == 0u)
            return 0;
    }
    return -1;
}

int mt6897_gicd_init(uintptr_t gicd_base, unsigned poll_limit,
                     struct mt6897_gicv3_info *out)
{
    if (gicd_base == 0 || poll_limit == 0)
        return -1;

    uint32_t typer = mt6897_mmio_read32(gicd_base + GICD_TYPER);
    uint32_t it_lines = typer & 0x1fu;
    uint32_t max_irqs = (it_lines + 1u) * 32u;
    if (max_irqs > 1020u)
        max_irqs = 1020u;

    /* Enable Non-Secure Group 1 interrupts with Affinity Routing (ARE_NS) */
    uint32_t ctlr = mt6897_mmio_read32(gicd_base + GICD_CTLR);
    ctlr |= GICD_CTLR_ARE_NS | GICD_CTLR_ENABLE_G1NS;
    mt6897_mmio_write32(gicd_base + GICD_CTLR, ctlr);
    mt6897_mmio_barrier();

    if (wait_gicd_rwp(gicd_base, poll_limit) != 0)
        return -1;

    if (out) {
        out->typer = typer;
        out->max_irqs = max_irqs;
    }
    return 0;
}

int mt6897_gicr_wake_cpu(uintptr_t gicr_base, unsigned cpu, unsigned poll_limit)
{
    if (gicr_base == 0 || cpu >= MT6897_GIC_MAX_CPUS || poll_limit == 0)
        return -1;

    uintptr_t frame = gicr_base + (uintptr_t)cpu * MT6897_GICR_STRIDE;
    uint32_t waker = mt6897_mmio_read32(frame + GICR_WAKER);
    waker &= ~GICR_WAKER_PROC_SLEEP;
    mt6897_mmio_write32(frame + GICR_WAKER, waker);
    mt6897_mmio_barrier();

    for (unsigned i = 0; i < poll_limit; i++) {
        if ((mt6897_mmio_read32(frame + GICR_WAKER) & GICR_WAKER_CHILD_ASLEEP) == 0u)
            return 0;
    }
    return -1;
}

int mt6897_gicd_spi_intid(unsigned dt_spi, unsigned max_irqs, unsigned *intid)
{
    if (!intid || dt_spi > 987u || max_irqs > 1020u || dt_spi + 32u >= max_irqs)
        return -1;
    *intid = dt_spi + 32u;
    return 0;
}

int mt6897_gicd_enable_spi(uintptr_t gicd_base, unsigned irq)
{
    if (gicd_base == 0 || irq < 32u || irq >= 1020u)
        return -1;
    mt6897_mmio_write32(gicd_base + GICD_ISENABLER(irq / 32u), 1u << (irq % 32u));
    mt6897_mmio_barrier();
    return 0;
}

int mt6897_gicd_disable_spi(uintptr_t gicd_base, unsigned irq)
{
    if (gicd_base == 0 || irq < 32u || irq >= 1020u)
        return -1;
    mt6897_mmio_write32(gicd_base + GICD_ICENABLER(irq / 32u), 1u << (irq % 32u));
    mt6897_mmio_barrier();
    return 0;
}

int mt6897_gicr_enable_ppi(uintptr_t gicr_base, unsigned cpu, unsigned irq)
{
    if (gicr_base == 0 || cpu >= MT6897_GIC_MAX_CPUS || irq >= 32u)
        return -1;
    uintptr_t frame = gicr_base + (uintptr_t)cpu * MT6897_GICR_STRIDE;
    mt6897_mmio_write32(frame + GICR_ISENABLER0, 1u << irq);
    mt6897_mmio_barrier();
    return 0;
}
