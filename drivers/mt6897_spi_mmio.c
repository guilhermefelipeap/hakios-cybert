/*
 * mt6897_spi_mmio.c — Real MMIO MediaTek SPI master FIFO driver for MT6897.
 */
#include "mt6897_spi_mmio.h"
#include "mt6897_mmio.h"

static int wait_spi_idle(const struct mt6897_spi_cfg *cfg)
{
    for (unsigned i = 0; i < cfg->poll_limit; i++) {
        if ((mt6897_mmio_read32(cfg->base + MTK_SPI_STATUS1_REG) & MTK_SPI_STATUS1_IDLE) != 0u)
            return 0;
    }
    return -1;
}

int mt6897_spi_reset(const struct mt6897_spi_cfg *cfg)
{
    if (!cfg || cfg->base == 0 || cfg->poll_limit == 0)
        return -1;

    mt6897_mmio_write32(cfg->base + MTK_SPI_CMD_REG, MTK_SPI_CMD_RST);
    mt6897_mmio_barrier();
    mt6897_mmio_write32(cfg->base + MTK_SPI_CMD_REG, 0u);
    mt6897_mmio_barrier();
    return wait_spi_idle(cfg);
}

int mt6897_spi_xfer_fifo(const struct mt6897_spi_cfg *cfg,
                         const uint8_t *tx, uint8_t *rx, size_t len)
{
    if (!cfg || cfg->base == 0 || cfg->poll_limit == 0)
        return -1;
    if (len == 0 || len > MTK_SPI_MAX_FIFO_BYTES)
        return -1;
    if (!tx && !rx)
        return -1;

    if (wait_spi_idle(cfg) != 0)
        return -1;

    /* Select PAD_SEL mux and configure packet length (1 packet of len bytes) */
    mt6897_mmio_write32(cfg->base + MTK_SPI_PAD_SEL_REG, (uint32_t)cfg->pad_sel & 0x7u);
    uint32_t cfg1 = ((uint32_t)(len - 1u) << 16);
    mt6897_mmio_write32(cfg->base + MTK_SPI_CFG1_REG, cfg1);

    /* Load TX FIFO in 32-bit words */
    size_t words = (len + 3u) / 4u;
    for (size_t w = 0; w < words; w++) {
        uint32_t word = 0u;
        for (size_t b = 0; b < 4u; b++) {
            size_t idx = w * 4u + b;
            if (idx < len && tx)
                word |= ((uint32_t)tx[idx]) << (b * 8u);
        }
        mt6897_mmio_write32(cfg->base + MTK_SPI_TX_DATA_REG, word);
    }

    /* Trigger MSB-first FIFO transfer */
    uint32_t cmd = MTK_SPI_CMD_TXMSBF | MTK_SPI_CMD_RXMSBF | MTK_SPI_CMD_ACT;
    mt6897_mmio_write32(cfg->base + MTK_SPI_CMD_REG, cmd);
    mt6897_mmio_barrier();

    if (wait_spi_idle(cfg) != 0)
        return -1;

    /* Drain RX FIFO */
    for (size_t w = 0; w < words; w++) {
        uint32_t word = mt6897_mmio_read32(cfg->base + MTK_SPI_RX_DATA_REG);
        if (rx) {
            for (size_t b = 0; b < 4u; b++) {
                size_t idx = w * 4u + b;
                if (idx < len)
                    rx[idx] = (uint8_t)((word >> (b * 8u)) & 0xffu);
            }
        }
    }

    /* Clear finish status by reading STATUS0 */
    (void)mt6897_mmio_read32(cfg->base + MTK_SPI_STATUS0_REG);
    return 0;
}
