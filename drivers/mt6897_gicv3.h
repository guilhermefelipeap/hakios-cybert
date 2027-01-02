/*
 * mt6897_gicv3.h — Real MMIO ARM GICv3 distributor/redistributor driver for MT6897.
 *
 * Confirmed MT6897 bases (boards/cybert/soc.dtsi & vendor DTB):
 *   GICD: 0x0c400000 (size 0x40000)
 *   GICR: 0x0c440000 (size 0x200000, stride 0x20000 per CPU, 8 cores)
 *
 * Register offsets follow the ARM GICv3 Architecture Specification.
 * Cross-compiled for AArch64 and verified with mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_GICV3_H
#define MT6897_GICV3_H

#include <stdint.h>

#define MT6897_GICD_BASE        0x0c400000u
#define MT6897_GICR_BASE        0x0c440000u
#define MT6897_GICR_STRIDE      0x00020000u /* 64 KiB RD_base + 64 KiB SGI_base */
#define MT6897_GIC_MAX_CPUS     8u

/* Standard ARM GICv3 Distributor offsets */
#define GICD_CTLR               0x0000u
#define GICD_TYPER              0x0004u
#define GICD_ISENABLER(n)       (0x0100u + ((n) * 4u))
#define GICD_ICENABLER(n)       (0x0180u + ((n) * 4u))
#define GICD_IPRIORITYR(n)      (0x0400u + ((n) * 4u))

#define GICD_CTLR_ENABLE_G1NS   (1u << 1)
#define GICD_CTLR_ARE_NS        (1u << 4)
#define GICD_CTLR_RWP           (1u << 31)

/* Standard ARM GICv3 Redistributor offsets (per CPU frame) */
#define GICR_TYPER_LO           0x0008u
#define GICR_TYPER_HI           0x000cu
#define GICR_WAKER              0x0014u
#define GICR_SGI_BASE_OFF       0x10000u
#define GICR_ISENABLER0         (GICR_SGI_BASE_OFF + 0x0100u)
#define GICR_ICENABLER0         (GICR_SGI_BASE_OFF + 0x0180u)

#define GICR_WAKER_PROC_SLEEP   (1u << 1)
#define GICR_WAKER_CHILD_ASLEEP (1u << 2)

struct mt6897_gicv3_info {
    uint32_t typer;
    uint32_t max_irqs;
};

int mt6897_gicd_init(uintptr_t gicd_base, unsigned poll_limit,
                     struct mt6897_gicv3_info *out);
int mt6897_gicr_wake_cpu(uintptr_t gicr_base, unsigned cpu, unsigned poll_limit);
/* DT SPI index 0 corresponds to architectural INTID 32. No MMIO access.
 * max_irqs is the exclusive INTID bound reported by mt6897_gicd_init. */
int mt6897_gicd_spi_intid(unsigned dt_spi, unsigned max_irqs, unsigned *intid);
/* irq below denotes an architectural INTID, never a raw DT SPI index. */
int mt6897_gicd_enable_spi(uintptr_t gicd_base, unsigned irq);
int mt6897_gicd_disable_spi(uintptr_t gicd_base, unsigned irq);
int mt6897_gicr_enable_ppi(uintptr_t gicr_base, unsigned cpu, unsigned irq);

#endif /* MT6897_GICV3_H */
