/*
 * cybert_goodix_spi.c — Goodix GT9916S (Berlin-D) SPI touch protocol driver.
 */
#include "cybert_goodix_spi.h"

#define GOODIX_PID_REG 0x10018u

int cybert_goodix_spi_read(const struct mt6897_spi_cfg *spi, uint32_t reg_addr,
                           uint8_t *out, size_t len)
{
    if (!spi || !out || len == 0 || len > GOODIX_SPI_MAX_DATA)
        return -1;

    uint8_t tx[MTK_SPI_MAX_FIFO_BYTES];
    uint8_t rx[MTK_SPI_MAX_FIFO_BYTES];
    size_t total = GOODIX_SPI_READ_HDR_LEN + len;

    for (size_t i = 0; i < total; i++) {
        tx[i] = 0u;
        rx[i] = 0u;
    }

    tx[0] = GOODIX_SPI_PREFIX_READ;
    tx[1] = (uint8_t)(reg_addr >> 24);
    tx[2] = (uint8_t)(reg_addr >> 16);
    tx[3] = (uint8_t)(reg_addr >> 8);
    tx[4] = (uint8_t)(reg_addr);
    /* tx[5..7] = 3 dummy clock bytes */

    if (mt6897_spi_xfer_fifo(spi, tx, rx, total) != 0)
        return -1;

    for (size_t i = 0; i < len; i++)
        out[i] = rx[GOODIX_SPI_READ_HDR_LEN + i];
    return 0;
}

int cybert_goodix_spi_check_pid(const struct mt6897_spi_cfg *spi)
{
    uint8_t pid[4] = {0, 0, 0, 0};
    if (cybert_goodix_spi_read(spi, GOODIX_PID_REG, pid, sizeof(pid)) != 0)
        return -1;
    if (pid[0] == '9' && pid[1] == '9' && pid[2] == '1' && pid[3] == '6')
        return 0;
    return -1;
}

static uint16_t sum16_bytes(const uint8_t *b, size_t n)
{
    uint16_t s = 0;
    for (size_t i = 0; i < n; i++)
        s = (uint16_t)(s + b[i]);
    return s;
}

int cybert_goodix_parse_frame(const uint8_t *pkt, size_t pkt_len,
                              struct goodix_touch_frame *out)
{
    if (!pkt || !out || pkt_len < 8u)
        return -1;

    out->count = 0;

    /* Berlin-D 8-byte header: bytes 0..5 payload, bytes 6..7 LE 16-bit checksum */
    uint16_t hdr_chk = (uint16_t)pkt[6] | ((uint16_t)pkt[7] << 8);
    if (sum16_bytes(pkt, 6u) != hdr_chk)
        return -1;

    /* Event type 0x80 = touch event; low 4 bits of byte 2 = touch count */
    if ((pkt[0] & 0x80u) == 0u)
        return 0;

    uint8_t npts = pkt[2] & 0x0fu;
    if (npts > GOODIX_MAX_POINTS)
        return -1;
    if (npts == 0u)
        return 0;

    size_t need = 8u + (size_t)npts * 8u + 2u; /* header + points + 2B data checksum */
    if (pkt_len < need)
        return -1;

    uint16_t data_chk = (uint16_t)pkt[8u + (size_t)npts * 8u] |
                        ((uint16_t)pkt[8u + (size_t)npts * 8u + 1u] << 8);
    if (sum16_bytes(pkt + 8u, (size_t)npts * 8u) != data_chk)
        return -1;

    for (uint8_t i = 0; i < npts; i++) {
        const uint8_t *p = pkt + 8u + (size_t)i * 8u;
        uint16_t x = (uint16_t)p[2] | ((uint16_t)p[3] << 8);
        uint16_t y = (uint16_t)p[4] | ((uint16_t)p[5] << 8);
        if (x > GOODIX_PANEL_MAX_X) x = GOODIX_PANEL_MAX_X;
        if (y > GOODIX_PANEL_MAX_Y) y = GOODIX_PANEL_MAX_Y;
        out->pts[i].id = p[0] & 0x0fu;
        out->pts[i].x = x;
        out->pts[i].y = y;
        out->pts[i].pressure = (uint16_t)p[6] | ((uint16_t)p[7] << 8);
    }
    out->count = npts;
    return 0;
}
