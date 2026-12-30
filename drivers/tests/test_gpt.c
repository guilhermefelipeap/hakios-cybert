/*
 * Host unit tests for cybert_gpt.c (UEFI GPT CRC32 + darwin write-guard).
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../cybert_gpt.h"

static void wr_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static void wr_le64(uint8_t *p, uint64_t v)
{
    wr_le32(p, (uint32_t)v);
    wr_le32(p + 4, (uint32_t)(v >> 32));
}

static void set_entry(uint8_t *e, uint64_t flba, uint64_t llba, const char *name)
{
    memset(e, 0, 128);
    e[0] = 0x11; /* non-zero type GUID */
    wr_le64(e + 32, flba);
    wr_le64(e + 40, llba);
    for (size_t i = 0; name[i] && i < 36; i++) {
        e[56 + i * 2] = (uint8_t)name[i];
        e[56 + i * 2 + 1] = 0;
    }
}

int main(void)
{
    /* Standard IEEE 802.3 CRC32 check vector ("123456789" -> 0xcbf43926) */
    assert(cybert_crc32("123456789", 9) == 0xcbf43926u);

    uint8_t hdr[92];
    uint8_t entries[128 * 4];
    memset(hdr, 0, sizeof(hdr));
    memset(entries, 0, sizeof(entries));

    set_entry(entries + 0 * 128, 0x59000ULL, 0x5cfffULL, "boot_a");
    set_entry(entries + 1 * 128, 0x86000ULL, 0x89fffULL, "boot_b");
    set_entry(entries + 2 * 128, 0x500000ULL, 0x5fffffULL, "darwin");

    wr_le64(hdr + 0, GPT_HEADER_MAGIC);
    wr_le32(hdr + 8, 0x00010000u);
    wr_le32(hdr + 12, 92u);
    wr_le64(hdr + 40, 0x100ULL);     /* first_usable_lba */
    wr_le64(hdr + 48, 0xffffffULL);  /* last_usable_lba */
    wr_le64(hdr + 72, 2ULL);
    wr_le32(hdr + 80, 4u);
    wr_le32(hdr + 84, 128u);
    wr_le32(hdr + 88, cybert_crc32(entries, sizeof(entries)));
    wr_le32(hdr + 16, cybert_crc32(hdr, sizeof(hdr)));

    struct cybert_gpt_partition darwin;
    assert(cybert_gpt_find_partition(hdr, sizeof(hdr), entries, sizeof(entries),
                                     "darwin", &darwin) == 0);
    assert(darwin.valid == 1u);
    assert(darwin.first_lba == 0x500000ULL && darwin.last_lba == 0x5fffffULL);

    /* Allowed strictly inside darwin */
    assert(cybert_gpt_write_allowed(&darwin, 0x500000ULL, 1ULL) == 1);
    assert(cybert_gpt_write_allowed(&darwin, 0x5fffffULL, 1ULL) == 1);
    assert(cybert_gpt_write_allowed(&darwin, 0x500000ULL, 0x100000ULL) == 1);

    /* Blocked: boot_a, boundary overflow, zero blocks, uint64 wrap */
    assert(cybert_gpt_write_allowed(&darwin, 0x59000ULL, 1ULL) == 0);
    assert(cybert_gpt_write_allowed(&darwin, 0x5fffffULL, 2ULL) == 0);
    assert(cybert_gpt_write_allowed(&darwin, 0x500000ULL, 0ULL) == 0);
    assert(cybert_gpt_write_allowed(&darwin, 0x500000ULL, UINT64_MAX) == 0);

    /* Corrupt entry array CRC -> rejected */
    entries[0] ^= 0xffu;
    assert(cybert_gpt_find_partition(hdr, sizeof(hdr), entries, sizeof(entries),
                                     "darwin", &darwin) == -1);
    assert(darwin.valid == 0u);

    printf("cybert_gpt CRC32 + darwin write-guard tests OK\n");
    return 0;
}
