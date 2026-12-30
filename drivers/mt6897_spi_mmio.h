/*
 * mt6897_spi_mmio.h — Real MMIO MediaTek SPI master driver for MT6897 (cybert).
 *
 * Exact A171VVH.36-27 dtbo.img (fragment@78) confirms BOTH multi-source touch
 * controllers share the same SPI master:
 *   - CS 0: goodix,gt9916S (CSOT NT37706 panel)
 *   - CS 1: focaltech,fts  (Tianma VT D6126A panel)
 *
 * Uses the standard MediaTek spi-mt65xx FIFO-polling register layout
 * (parameterized via struct mt6897_spi_layout; base address and pad_sel
 * must be populated from the live FDT / fragment@78 target before HW use).
 *
 * Cross-compiled for AArch64 and verified with mock MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef MT6897_SPI_MMIO_H
#define MT6897_SPI_MMIO_H

#include <stdint.h>
#include <stddef.h>

/* Standard MediaTek spi-mt65xx register offsets */
#define MTK_SPI_CFG0_REG        0x0000u
#define MTK_SPI_CFG1_REG        0x0004u
#define MTK_SPI_TX_SRC_REG      0x0008u
#define MTK_SPI_RX_DST_REG      0x000cu
#define MTK_SPI_TX_DATA_REG     0x0010u
#define MTK_SPI_RX_DATA_REG     0x0014u
#define MTK_SPI_CMD_REG         0x0018u
#define MTK_SPI_STATUS0_REG     0x001cu
#define MTK_SPI_STATUS1_REG     0x0020u
#define MTK_SPI_CFG2_REG        0x0028u
#define MTK_SPI_PAD_SEL_REG     0x0034u

/* SPI_CMD bits */
#define MTK_SPI_CMD_ACT         (1u << 0)
#define MTK_SPI_CMD_RESUME      (1u << 1)
#define MTK_SPI_CMD_RST         (1u << 2)
#define MTK_SPI_CMD_TX_DMA      (1u << 10)
#define MTK_SPI_CMD_RX_DMA      (1u << 11)
#define MTK_SPI_CMD_TXMSBF      (1u << 12)
#define MTK_SPI_CMD_RXMSBF      (1u << 13)
#define MTK_SPI_CMD_RX_ENDIAN   (1u << 14)
#define MTK_SPI_CMD_TX_ENDIAN   (1u << 15)

/* SPI_STATUS1 busy bit (1 = idle, 0 = busy on spi-mt65xx) */
#define MTK_SPI_STATUS1_IDLE    (1u << 0)

#define MTK_SPI_MAX_FIFO_BYTES  32u

struct mt6897_spi_cfg {
    uintptr_t base;       /* SPI controller physical base (from live FDT) */
    uint8_t   cs;         /* Chip select (0 = Goodix GT9916S, 1 = FocalTech) */
    uint8_t   pad_sel;    /* MediaTek PAD_SEL mux value */
    unsigned  poll_limit; /* Bounded poll iterations (never hangs) */
};

int mt6897_spi_reset(const struct mt6897_spi_cfg *cfg);
int mt6897_spi_xfer_fifo(const struct mt6897_spi_cfg *cfg,
                         const uint8_t *tx, uint8_t *rx, size_t len);

#endif /* MT6897_SPI_MMIO_H */
