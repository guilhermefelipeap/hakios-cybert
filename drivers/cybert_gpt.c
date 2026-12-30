/*
 * cybert_gpt.c — Freestanding UEFI 2.10 GPT parser & darwin LBA write-guard.
 */
#include "cybert_gpt.h"

uint32_t cybert_crc32(const void *data, size_t len)
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t crc = 0xffffffffu;
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)p[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xedb88320u & mask);
        }
    }
    return ~crc;
}

static uint32_t rd_le32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd_le64(const uint8_t *p)
{
    return (uint64_t)rd_le32(p) | ((uint64_t)rd_le32(p + 4) << 32);
}

static int utf16le_matches_ascii(const uint8_t *utf16, size_t max_chars,
                                 const char *ascii)
{
    size_t i = 0;
    while (i < max_chars && ascii[i] != '\0') {
        uint16_t ch = (uint16_t)utf16[i * 2] | ((uint16_t)utf16[i * 2 + 1] << 8);
        if (ch != (uint16_t)(uint8_t)ascii[i])
            return 0;
        i++;
    }
    if (ascii[i] != '\0')
        return 0;
    if (i < max_chars) {
        uint16_t term = (uint16_t)utf16[i * 2] | ((uint16_t)utf16[i * 2 + 1] << 8);
        if (term != 0u)
            return 0;
    }
    return 1;
}

static int is_zero_guid(const uint8_t *guid)
{
    for (int i = 0; i < 16; i++) {
        if (guid[i] != 0u)
            return 0;
    }
    return 1;
}

int cybert_gpt_find_partition(const void *header_buf, size_t header_buf_len,
                              const void *entries_buf, size_t entries_buf_len,
                              const char *ascii_name,
                              struct cybert_gpt_partition *out)
{
    if (!header_buf || !entries_buf || !ascii_name || !out)
        return -1;

    out->first_lba = 0;
    out->last_lba = 0;
    out->valid = 0;

    if (header_buf_len < GPT_HEADER_MIN_SIZE)
        return -1;

    const uint8_t *hb = (const uint8_t *)header_buf;
    if (rd_le64(hb + 0) != GPT_HEADER_MAGIC)
        return -1;

    uint32_t hdr_size = rd_le32(hb + 12);
    uint32_t hdr_crc  = rd_le32(hb + 16);
    if (hdr_size < GPT_HEADER_MIN_SIZE || hdr_size > header_buf_len || hdr_size > 512u)
        return -1;

    /* Verify header CRC32 with header_crc32 field zeroed */
    uint8_t tmp[512];
    for (uint32_t i = 0; i < hdr_size; i++)
        tmp[i] = hb[i];
    tmp[16] = tmp[17] = tmp[18] = tmp[19] = 0u;
    if (cybert_crc32(tmp, hdr_size) != hdr_crc)
        return -1;

    uint64_t first_usable = rd_le64(hb + 40);
    uint64_t last_usable  = rd_le64(hb + 48);
    uint32_t num_entries  = rd_le32(hb + 80);
    uint32_t entry_size   = rd_le32(hb + 84);
    uint32_t array_crc    = rd_le32(hb + 88);

    if (entry_size < GPT_ENTRY_MIN_SIZE || num_entries == 0u || num_entries > 1024u)
        return -1;

    size_t array_bytes = (size_t)num_entries * (size_t)entry_size;
    if (array_bytes > entries_buf_len)
        return -1;
    if (cybert_crc32(entries_buf, array_bytes) != array_crc)
        return -1;

    const uint8_t *eb = (const uint8_t *)entries_buf;
    for (uint32_t i = 0; i < num_entries; i++) {
        const uint8_t *e = eb + (size_t)i * entry_size;
        if (is_zero_guid(e))
            continue;
        if (utf16le_matches_ascii(e + 56, 36u, ascii_name)) {
            uint64_t flba = rd_le64(e + 32);
            uint64_t llba = rd_le64(e + 40);
            if (flba < first_usable || llba > last_usable || llba < flba)
                return -1;
            out->first_lba = flba;
            out->last_lba = llba;
            out->valid = 1u;
            return 0;
        }
    }
    return -1;
}

int cybert_gpt_write_allowed(const struct cybert_gpt_partition *part,
                             uint64_t lba, uint64_t blocks)
{
    if (!part || !part->valid || blocks == 0ULL)
        return 0;
    if (lba < part->first_lba)
        return 0;
    /* Overflow-safe end LBA check */
    if (blocks - 1ULL > part->last_lba - lba)
        return 0;
    return 1;
}
