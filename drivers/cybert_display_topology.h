#ifndef CYBERT_DISPLAY_TOPOLOGY_H
#define CYBERT_DISPLAY_TOPOLOGY_H
#include <stdint.h>

/* Android FDT declarations from the owner's 2027-01-02 report.
 * This is a board inventory, not an active routing or DMA configuration. */
struct cybert_ovl_route {
    uint32_t base;
    unsigned dt_spi;
    unsigned iommu_ports[2];
};
#define CYBERT_DISPLAY_IOMMU_BASE 0x1e802000u
#define CYBERT_DISPLAY_IOMMU_SPI 442u
#define CYBERT_MDP_IOMMU_BASE 0x1e810000u
#define CYBERT_MDP_IOMMU_SPI 447u
#define CYBERT_DSI0_BASE 0x1400d000u
#define CYBERT_DSI0_SPI 368u
#define CYBERT_DSI1_BASE 0x1420d000u
#define CYBERT_DSI1_SPI 412u
#define CYBERT_DSI1_DT_ENABLED 0u
#define CYBERT_DSI_TE_PINCTRL_CELL 43u /* not a GIC SPI */
#define CYBERT_MALI_JOB_SPI 586u
#define CYBERT_MALI_MMU_SPI 585u
#define CYBERT_MALI_GPU_SPI 584u
#define CYBERT_MALI_EVENT_SPI 587u
#define CYBERT_MALI_PWR_SPI 588u

/* All eight OVL nodes reference the same declared display IOMMU provider.
 * The arguments below are DT port IDs, not addresses or larb indices. */
extern const struct cybert_ovl_route cybert_ovl_routes[8];
#endif
