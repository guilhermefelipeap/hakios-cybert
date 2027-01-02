#include <assert.h>
#include <stdio.h>
#include "../cybert_goodix_events.h"

static uint8_t report[GOODIX_REPORT_MAX_BYTES];
static unsigned calls, fail_at, change_at;
#define MOCK_REG 0x10203040u

int mt6897_spi_xfer_fifo(const struct mt6897_spi_cfg *cfg,
                         const uint8_t *tx, uint8_t *rx, size_t len)
{
    assert(cfg && len <= MTK_SPI_MAX_FIFO_BYTES && len > GOODIX_SPI_READ_HDR_LEN);
    assert(tx[0] == 0xf1 && !tx[5] && !tx[6] && !tx[7]);
    uint32_t addr = ((uint32_t)tx[1] << 24) | ((uint32_t)tx[2] << 16) |
                    ((uint32_t)tx[3] << 8) | tx[4];
    assert(addr >= MOCK_REG && addr - MOCK_REG + len - 8 <= sizeof(report));
    if (++calls == fail_at)
        return -1;
    for (size_t i = 8; i < len; ++i)
        rx[i] = report[addr - MOCK_REG + i - 8];
    if (calls == change_at)
        rx[9] ^= 1;
    return 0;
}

static void put16(uint8_t *p, unsigned n)
{
    p[0] = n;
    p[1] = n >> 8;
}

static void point(unsigned slot, uint8_t tag, unsigned x, unsigned y)
{
    uint8_t *p = report + 8 + slot * 8;
    p[0] = tag;
    put16(p + 2, x);
    put16(p + 4, y);
}

static size_t seal(unsigned count)
{
    report[0] = 0x80;
    report[2] = count;
    put16(report + 6, 0x80 + count);
    if (!count)
        return 8;
    unsigned sum = 0;
    for (unsigned i = 8; i < 8 + count * 8; ++i)
        sum += report[i];
    put16(report + 8 + count * 8, sum);
    return 10 + count * 8;
}

int main(void)
{
    struct goodix_tracker tracker = {0};
    struct goodix_event event;
    struct goodix_touch_frame frame;
    uint8_t idle[8] = {0};
    point(0, 0x70, 610, 1356);
    size_t len = seal(1);
    assert(cybert_goodix_event(&tracker, report, len, &event) == 1);
    assert(event.action == GOODIX_DOWN && event.id == 7);
    assert(event.x == 32767 && event.y == 32767);
    assert(!cybert_goodix_event(&tracker, report, len, &event));
    assert(!cybert_goodix_event(&tracker, idle, sizeof(idle), &event));
    for (size_t n = 0; n < len; ++n)
        assert(cybert_goodix_event(&tracker, report, n, &event) == -1);
    report[6] ^= 1;
    assert(cybert_goodix_event(&tracker, report, len, &event) == -1);
    report[6] ^= 1;
    report[17] ^= 1;
    assert(cybert_goodix_event(&tracker, report, len, &event) == -1);
    assert(tracker.active && tracker.id == 7);

    /* Reordered contacts, duplicate ID, then primary lifted before secondary. */
    point(0, 0x20, 0, 0);
    point(1, 0x70, 1220, 2712);
    len = seal(2);
    assert(cybert_goodix_event(&tracker, report, len, &event) == 1);
    assert(event.action == GOODIX_MOVE && event.id == 7);
    assert(event.x == 65535 && event.y == 65535);
    point(1, 0x20, 123, 456);
    len = seal(2);
    assert(cybert_goodix_event(&tracker, report, len, &event) == -1);
    len = seal(1);
    assert(cybert_goodix_event(&tracker, report, len, &event) == 1);
    assert(event.action == GOODIX_UP && event.id == 7 && event.y == 65535);
    assert(!cybert_goodix_event(&tracker, report, len, &event));
    assert(!cybert_goodix_event(&tracker, report, seal(0), &event));
    assert(cybert_goodix_event(&tracker, report, seal(1), &event) == 1);
    assert(event.action == GOODIX_DOWN && event.id == 2 && !event.x && !event.y);
    assert(cybert_goodix_event(&tracker, report, seal(0), &event) == 1);
    assert(event.action == GOODIX_UP);

    point(0, 0x01, 100, 200);
    point(1, 0x13, 100, 200);
    assert(!cybert_goodix_event(&tracker, report, seal(2), &event));
    point(0, 0xa0, 123, 456);
    assert(cybert_goodix_parse_frame(report, seal(1), &frame) == -1);
    for (unsigned i = 0; i < 10; ++i)
        point(i, i << 4, 100+i, 200+i);
    assert(!cybert_goodix_parse_frame(report, seal(10), &frame));
    assert(frame.count == 10 && frame.pts[9].id == 9);
    struct mt6897_spi_cfg spi = {0};
    uint8_t packet[GOODIX_REPORT_MAX_BYTES];
    assert(cybert_goodix_spi_report(&spi, MOCK_REG, packet, sizeof(packet)) == 90);
    assert(calls == 6); /* header, 24 + 24 + 24 + 10 bytes, header */
    assert(!cybert_goodix_parse_frame(packet, sizeof(packet), &frame));
    assert(frame.count == 10 && frame.pts[9].y == 209);
    for (unsigned i = 1; i <= 6; ++i) {
        calls = 0;
        fail_at = i;
        assert(cybert_goodix_spi_report(&spi, MOCK_REG, packet, sizeof(packet)) == -1);
        assert(calls == i);
    }
    calls = fail_at = 0;
    change_at = 6;
    assert(cybert_goodix_spi_report(&spi, MOCK_REG, packet, sizeof(packet)) == -1);
    calls = change_at = 0;
    assert(cybert_goodix_spi_report(&spi, MOCK_REG, packet, 89) == -1);
    assert(calls == 1);
    assert(cybert_goodix_spi_report(&spi, UINT32_MAX, packet, sizeof(packet)) == -1);
    assert(calls == 1);
    report[2] = 11;
    report[6] = 0x8b;
    assert(cybert_goodix_parse_frame(report, sizeof(report), &frame) == -1);
    /* Timed recovery, including unsigned clock wrap and corrupt reports. */
    struct goodix_timed_tracker timed = {0};
    point(0, 0x70, 610, 1356);
    len = seal(1);
    assert(cybert_goodix_timed_event(&timed, report, len, UINT32_MAX - 9, &event) == 1);
    assert(!cybert_goodix_timeout(&timed, 4, 20, &event));
    assert(cybert_goodix_timed_event(&timed, report, len - 1, 5, &event) == -1);
    assert(cybert_goodix_timeout(&timed, 10, 20, &event) == 1);
    assert(event.action == GOODIX_UP && event.id == 7);
    assert(!cybert_goodix_timeout(&timed, 11, 20, &event));
    assert(!cybert_goodix_timed_event(&timed, report, len, 12, &event));
    assert(!cybert_goodix_timed_event(&timed, report, seal(0), 13, &event));
    assert(cybert_goodix_timed_event(&timed, report, seal(1), 14, &event) == 1);
    assert(!cybert_goodix_timed_event(&timed, report, len, 25, &event));
    assert(!cybert_goodix_timeout(&timed, 34, 20, &event));
    assert(cybert_goodix_timeout(&timed, 45, 20, &event) == 1);
    assert(cybert_goodix_timeout(&timed, 46, 0, &event) == -1);
    puts("Goodix contact lifecycle OK");
}
