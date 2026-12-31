/*
 * cybert_goodix_spi.h — Goodix GT9916S (Berlin-D) SPI touch protocol driver
 * for Motorola Edge 60 Pro (cybert, CSOT NT37706 panel, spi2 CS0).
 *
 * Bridges mt6897_spi_mmio to the Goodix Berlin-D SPI framing:
 *   Read:  [0xF1, addr[31:24], addr[23:16], addr[15:8], addr[7:0], dummy x3, data...]
 *   Write: [0xF0, addr[31:24], addr[23:16], addr[15:8], addr[7:0], data...]
 *
 * Cross-compiled for AArch64 and verified with mock SPI MMIO in host tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef CYBERT_GOODIX_SPI_H
#define CYBERT_GOODIX_SPI_H

#include <stdint.h>
#include <stddef.h>
#include "mt6897_spi_mmio.h"

#define GOODIX_SPI_PREFIX_WRITE 0xf0u
#define GOODIX_SPI_PREFIX_READ  0xf1u
#define GOODIX_SPI_READ_HDR_LEN 8u  /* 1 prefix + 4 addr + 3 dummy */
#define GOODIX_SPI_MAX_DATA     24u /* fits in 32-byte MTK SPI FIFO */

#define GOODIX_MAX_POINTS       10u
#define GOODIX_REPORT_MAX_BYTES (10u + 8u * GOODIX_MAX_POINTS)
#define GOODIX_PANEL_MAX_X      1220u
#define GOODIX_PANEL_MAX_Y      2712u

struct goodix_touch_point {
    uint8_t  id;
    uint16_t x;
    uint16_t y;
    uint16_t pressure;
};

struct goodix_touch_frame {
    uint8_t count;
    struct goodix_touch_point pts[GOODIX_MAX_POINTS];
};

int cybert_goodix_spi_read(const struct mt6897_spi_cfg *spi, uint32_t reg_addr,
                           uint8_t *out, size_t len);
int cybert_goodix_spi_check_pid(const struct mt6897_spi_cfg *spi);

/* Read a report without acknowledging it. Returns length or -1. Discard
 * partial output on error. Pass successful reads to the parser for body
 * checksum and contact validation. The caller supplies the report address. */
int cybert_goodix_spi_report(const struct mt6897_spi_cfg *spi, uint32_t reg,
                             uint8_t *pkt, size_t capacity);

/* Berlin-D model: 8-byte header, N records of 8 bytes and, for N > 0,
 * a 2-byte checksum. The high nibble is the contact ID, low nibble the kind.
 * Non-touch reports and stylus records produce no finger points. */
int cybert_goodix_parse_frame(const uint8_t *pkt, size_t pkt_len,
                              struct goodix_touch_frame *out);

#endif /* CYBERT_GOODIX_SPI_H */
