/*
 * Host mock-MMIO unit tests for mt6897_gicv3.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../mt6897_gicv3.h"
#include "../cybert_display_topology.h"
#include "../mt6897_mmio.h"

static uint32_t g_gicd_ctlr;
static uint32_t g_gicd_typer = 0x0000000fu; /* (15+1)*32 = 512 IRQs */
static uint32_t g_gicr_waker[8];
static uintptr_t g_last_addr;
static uint32_t g_last_val;
static int g_force_rwp;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MT6897_GICD_BASE + GICD_CTLR)
        return g_force_rwp ? (g_gicd_ctlr | GICD_CTLR_RWP) : g_gicd_ctlr;
    if (addr == MT6897_GICD_BASE + GICD_TYPER)
        return g_gicd_typer;
    for (unsigned c = 0; c < 8u; c++) {
        if (addr == MT6897_GICR_BASE + (uintptr_t)c * MT6897_GICR_STRIDE + GICR_WAKER)
            return g_gicr_waker[c];
    }
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    g_last_addr = addr;
    g_last_val = val;
    if (addr == MT6897_GICD_BASE + GICD_CTLR) {
        g_gicd_ctlr = val;
    } else {
        for (unsigned c = 0; c < 8u; c++) {
            if (addr == MT6897_GICR_BASE + (uintptr_t)c * MT6897_GICR_STRIDE + GICR_WAKER) {
                /* Clearing ProcessorSleep clears ChildrenAsleep in mock */
                g_gicr_waker[c] = (val & GICR_WAKER_PROC_SLEEP) ?
                    (val | GICR_WAKER_CHILD_ASLEEP) : (val & ~GICR_WAKER_CHILD_ASLEEP);
            }
        }
    }
}

int main(void)
{
    struct mt6897_gicv3_info info;
    unsigned intid = 0;
    assert(mt6897_gicd_spi_intid(387, 992, &intid) == 0 && intid == 419);
    assert(mt6897_gicd_spi_intid(586, 992, &intid) == 0 && intid == 618);
    assert(mt6897_gicd_spi_intid(586, 512, &intid) == -1 && intid == 618);
    assert(mt6897_gicd_spi_intid(987, 1020, &intid) == 0 && intid == 1019);
    assert(mt6897_gicd_spi_intid(988, 1020, &intid) == -1);
    assert(mt6897_gicd_spi_intid(0, 32, &intid) == -1);
    assert(mt6897_gicd_spi_intid(0, 1021, &intid) == -1);
    assert(mt6897_gicd_spi_intid(0, 992, 0) == -1);

    /* Board DT inventory only: no MMIO accesses for these conversions. */
    const unsigned ports[8][2] = {{1,0},{34,33},{4,3},{37,36},
                                  {641,640},{674,673},{644,643},{677,676}};
    for (unsigned i = 0; i < 8; i++) {
        const struct cybert_ovl_route *r = &cybert_ovl_routes[i];
        assert(r->base == (i < 4 ? 0x14402000u : 0x14602000u) + (i % 4u)*0x1000u);
        assert(r->iommu_ports[0] == ports[i][0] && r->iommu_ports[1] == ports[i][1]);
        assert(mt6897_gicd_spi_intid(r->dt_spi, 992, &intid) == 0);
        assert(intid == (i < 4 ? 419u : 463u) + i % 4u);
    }
    assert(CYBERT_DISPLAY_IOMMU_BASE != CYBERT_MDP_IOMMU_BASE);
    assert(CYBERT_DSI1_DT_ENABLED == 0);
    assert(mt6897_gicd_spi_intid(CYBERT_DSI0_SPI, 992, &intid) == 0 && intid == 400);
    assert(mt6897_gicd_spi_intid(CYBERT_DISPLAY_IOMMU_SPI, 992, &intid) == 0 && intid == 474);
    assert(mt6897_gicd_spi_intid(CYBERT_MALI_GPU_SPI, 992, &intid) == 0 && intid == 616);
    assert(g_last_addr == 0);
    printf("Cybert display DT topology + GIC SPI/INTID checks OK\n");

    assert(mt6897_gicd_init(0, 100, &info) == -1);
    assert(mt6897_gicd_init(MT6897_GICD_BASE, 100, &info) == 0);
    assert(info.max_irqs == 512u);
    assert((g_gicd_ctlr & (GICD_CTLR_ARE_NS | GICD_CTLR_ENABLE_G1NS)) ==
           (GICD_CTLR_ARE_NS | GICD_CTLR_ENABLE_G1NS));

    /* Bounded RWP timeout */
    g_force_rwp = 1;
    assert(mt6897_gicd_init(MT6897_GICD_BASE, 10, &info) == -1);
    g_force_rwp = 0;

    /* Wake CPU 3 redistributor */
    g_gicr_waker[3] = GICR_WAKER_PROC_SLEEP | GICR_WAKER_CHILD_ASLEEP;
    assert(mt6897_gicr_wake_cpu(MT6897_GICR_BASE, 3, 100) == 0);
    assert((g_gicr_waker[3] & (GICR_WAKER_PROC_SLEEP | GICR_WAKER_CHILD_ASLEEP)) == 0u);
    assert(mt6897_gicr_wake_cpu(MT6897_GICR_BASE, 8, 100) == -1);

    /* Enable/disable SPI 96 (reg index 3, bit 0) */
    assert(mt6897_gicd_enable_spi(MT6897_GICD_BASE, 31) == -1);
    assert(mt6897_gicd_enable_spi(MT6897_GICD_BASE, 96) == 0);
    assert(g_last_addr == MT6897_GICD_BASE + GICD_ISENABLER(3));
    assert(g_last_val == 1u);

    assert(mt6897_gicd_disable_spi(MT6897_GICD_BASE, 96) == 0);
    assert(g_last_addr == MT6897_GICD_BASE + GICD_ICENABLER(3));
    assert(g_last_val == 1u);

    /* Enable generic timer PPI 30 on CPU 0 */
    assert(mt6897_gicr_enable_ppi(MT6897_GICR_BASE, 0, 30) == 0);
    assert(g_last_addr == MT6897_GICR_BASE + GICR_ISENABLER0);
    assert(g_last_val == (1u << 30));

    printf("mt6897_gicv3 MMIO mock tests OK\n");
    return 0;
}
