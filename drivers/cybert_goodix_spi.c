/*
 * cybert_goodix_spi.c — Goodix GT9916S (Berlin-D) SPI touch protocol driver.
 */
#include "cybert_goodix_spi.h"

static uint16_t sum16_bytes(const uint8_t *b, size_t n)
{
    uint16_t s = 0;
    for (size_t i = 0; i < n; i++)
        s = (uint16_t)(s + b[i]);
    return s;
}

#ifndef CYBERT_GOODIX_DECODE_ONLY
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

int cybert_goodix_spi_report(const struct mt6897_spi_cfg *spi, uint32_t reg,
                             uint8_t *pkt, size_t capacity)
{
    if (!pkt || capacity < 8 || reg > UINT32_MAX - 7 ||
        cybert_goodix_spi_read(spi, reg, pkt, 8) ||
        sum16_bytes(pkt, 6) != ((unsigned)pkt[6] | ((unsigned)pkt[7] << 8)))
        return -1;
    unsigned count = pkt[2] & 15u;
    if (!(pkt[0] & 0x80u) || !count)
        return 8;
    size_t size = 10 + count * 8;
    if (count > GOODIX_MAX_POINTS || size > capacity || size - 1 > UINT32_MAX - reg)
        return -1;
    for (size_t offset = 8; offset < size;) {
        size_t n = size - offset;
        if (n > GOODIX_SPI_MAX_DATA)
            n = GOODIX_SPI_MAX_DATA;
        if (cybert_goodix_spi_read(spi, reg + offset, pkt + offset, n))
            return -1;
        offset += n;
    }
    /* Reject a report that changed its header during the FIFO reads. */
    uint8_t check[8];
    if (cybert_goodix_spi_read(spi, reg, check, sizeof(check)))
        return -1;
    for (unsigned i = 0; i < sizeof(check); ++i)
        if (check[i] != pkt[i])
            return -1;
    return (int)size;
}
#endif

int cybert_goodix_parse_frame(const uint8_t *pkt, size_t pkt_len,
                              struct goodix_touch_frame *out)
{
    if (!out)
        return -1;
    out->count = 0;
    if (!pkt || pkt_len < 8u)
        return -1;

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

    unsigned seen = 0;
    uint8_t fingers = 0;
    for (uint8_t i = 0; i < npts; i++) {
        const uint8_t *p = pkt + 8u + (size_t)i * 8u;
        uint8_t id = p[0] >> 4, kind = p[0] & 15u;
        if (kind == 1 || kind == 3)
            continue; /* stylus */
        if (id >= GOODIX_MAX_POINTS || (seen & (1u << id)))
            return -1;
        seen |= 1u << id;
        uint16_t x = (uint16_t)p[2] | ((uint16_t)p[3] << 8);
        uint16_t y = (uint16_t)p[4] | ((uint16_t)p[5] << 8);
        if (x > GOODIX_PANEL_MAX_X) x = GOODIX_PANEL_MAX_X;
        if (y > GOODIX_PANEL_MAX_Y) y = GOODIX_PANEL_MAX_Y;
        out->pts[fingers].id = id;
        out->pts[fingers].x = x;
        out->pts[fingers].y = y;
        out->pts[fingers].pressure = (uint16_t)p[6] | ((uint16_t)p[7] << 8);
        ++fingers;
    }
    out->count = fingers;
    return 0;
}
