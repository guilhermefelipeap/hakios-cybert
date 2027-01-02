/*
 * Host unit tests for cybert_goodix_spi.c (SPI framing + packet parser).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../cybert_goodix_spi.h"
#include "../mt6897_mmio.h"

#define MOCK_SPI2_BASE 0x1100b000u

static uint32_t g_rx_words[8];
static size_t g_rx_i;

uint32_t mt6897_mmio_read32(uintptr_t addr)
{
    if (addr == MOCK_SPI2_BASE + MTK_SPI_STATUS1_REG)
        return MTK_SPI_STATUS1_IDLE;
    if (addr == MOCK_SPI2_BASE + MTK_SPI_RX_DATA_REG)
        return (g_rx_i < 8u) ? g_rx_words[g_rx_i++] : 0u;
    return 0;
}

void mt6897_mmio_write32(uintptr_t addr, uint32_t val)
{
    (void)addr;
    (void)val;
}

int main(void)
{
    struct mt6897_spi_cfg spi = {
        .base = MOCK_SPI2_BASE, .cs = 0, .pad_sel = 0, .poll_limit = 100
    };

    /* 8 header bytes (2 words) + 4 payload bytes ("9916") in word 2 */
    g_rx_i = 0;
    g_rx_words[0] = 0;
    g_rx_words[1] = 0;
    g_rx_words[2] = (uint32_t)'9' | ((uint32_t)'9' << 8) |
                    ((uint32_t)'1' << 16) | ((uint32_t)'6' << 24);
    assert(cybert_goodix_spi_check_pid(&spi) == 0);

    /* Build a valid 1-finger Berlin-D touch packet at (610, 1356) */
    uint8_t pkt[8 + 8 + 2];
    memset(pkt, 0, sizeof(pkt));
    pkt[0] = 0x80u; /* touch event */
    pkt[2] = 1u;    /* 1 point */
    uint16_t hsum = (uint16_t)(pkt[0] + pkt[2]);
    pkt[6] = (uint8_t)(hsum & 0xffu);
    pkt[7] = (uint8_t)(hsum >> 8);

    pkt[8] = 0x10u; /* finger id 1 */
    pkt[10] = (uint8_t)(610u & 0xffu);
    pkt[11] = (uint8_t)(610u >> 8);
    pkt[12] = (uint8_t)(1356u & 0xffu);
    pkt[13] = (uint8_t)(1356u >> 8);
    pkt[14] = 40u;
    uint16_t dsum = 0;
    for (int i = 8; i < 16; i++)
        dsum = (uint16_t)(dsum + pkt[i]);
    pkt[16] = (uint8_t)(dsum & 0xffu);
    pkt[17] = (uint8_t)(dsum >> 8);

    struct goodix_touch_frame f;
    assert(cybert_goodix_parse_frame(pkt, sizeof(pkt), &f) == 0);
    assert(f.count == 1u);
    assert(f.pts[0].id == 1u && f.pts[0].x == 610u && f.pts[0].y == 1356u);
    assert(f.pts[0].pressure == 40u);

    /* Corrupt checksum -> rejected */
    pkt[17] ^= 0xffu;
    assert(cybert_goodix_parse_frame(pkt, sizeof(pkt), &f) == -1);

    printf("cybert_goodix_spi protocol tests OK\n");
    return 0;
}
