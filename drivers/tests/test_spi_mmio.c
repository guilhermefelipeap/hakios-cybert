/*
 * Host mock-MMIO unit tests for mt6897_spi_mmio.c.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../mt6897_spi_mmio.h"
#include "../mt6897_mmio.h"

#define MOCK_SPI_BASE 0x1100a000u

static uint32_t g_tx_fifo[8];
static size_t g_tx_idx;
static uint32_t g_rx_fifo[8];
static size_t g_rx_idx;
static uint32_t g_last_cmd;
static uint32_t g_last_cfg1;
static int g_force_busy;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MOCK_SPI_BASE + MTK_SPI_STATUS1_REG)
        return g_force_busy ? 0u : MTK_SPI_STATUS1_IDLE;
    if (addr == MOCK_SPI_BASE + MTK_SPI_RX_DATA_REG)
        return (g_rx_idx < 8u) ? g_rx_fifo[g_rx_idx++] : 0u;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    if (addr == MOCK_SPI_BASE + MTK_SPI_TX_DATA_REG) {
        if (g_tx_idx < 8u)
            g_tx_fifo[g_tx_idx++] = val;
    } else if (addr == MOCK_SPI_BASE + MTK_SPI_CMD_REG) {
        g_last_cmd = val;
    } else if (addr == MOCK_SPI_BASE + MTK_SPI_CFG1_REG) {
        g_last_cfg1 = val;
    }
}

int main(void)
{
    struct mt6897_spi_cfg cfg = {
        .base = MOCK_SPI_BASE, .cs = 0, .pad_sel = 1, .poll_limit = 100
    };

    /* Validation */
    uint8_t tx[4] = {0xaa, 0xbb, 0xcc, 0xdd};
    uint8_t rx[4] = {0};
    assert(mt6897_spi_xfer_fifo(&cfg, tx, rx, 0) == -1);
    assert(mt6897_spi_xfer_fifo(&cfg, tx, rx, 33) == -1);
    assert(mt6897_spi_reset(&cfg) == 0);

    /* Simulate Goodix GT9916S product ID "9916" response */
    g_tx_idx = 0;
    g_rx_idx = 0;
    g_rx_fifo[0] = (uint32_t)'9' | ((uint32_t)'9' << 8) |
                   ((uint32_t)'1' << 16) | ((uint32_t)'6' << 24);

    assert(mt6897_spi_xfer_fifo(&cfg, tx, rx, 4) == 0);
    assert(g_tx_idx == 1 && g_tx_fifo[0] == 0xddccbbaau);
    assert(g_last_cfg1 == (3u << 16));
    assert((g_last_cmd & MTK_SPI_CMD_ACT) != 0u);
    assert(memcmp(rx, "9916", 4) == 0);

    /* Bounded timeout when controller stays busy */
    g_force_busy = 1;
    assert(mt6897_spi_xfer_fifo(&cfg, tx, rx, 4) == -1);
    g_force_busy = 0;

    printf("mt6897_spi_mmio mock tests OK\n");
    return 0;
}
