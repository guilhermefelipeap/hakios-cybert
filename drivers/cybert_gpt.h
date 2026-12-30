/*
 * cybert_gpt.h — Freestanding UEFI 2.10 GPT parser & darwin LBA write-guard.
 *
 * Enforces Phase 5 dual-boot safety (docs/PLAN.md):
 *   - Parses 4096-byte UFS GPT header ("EFI PART") with full IEEE CRC32 check
 *     on both header and partition entry array.
 *   - Locates the dedicated "darwin" partition by UTF-16LE name.
 *   - Hard-blocks any LBA write outside [first_lba, last_lba] so boot_a,
 *     boot_b, lk, preloader, seccfg, super, and userdata can never be touched.
 *
 * Cross-compiled for AArch64 and verified with host unit tests;
 * NOT YET RUN ON THE PHYSICAL PHONE.
 */
#ifndef CYBERT_GPT_H
#define CYBERT_GPT_H

#include <stdint.h>
#include <stddef.h>

#define CYBERT_UFS_BLOCK_SIZE   4096u
#define GPT_HEADER_MAGIC        0x5452415020494645ULL /* "EFI PART" LE */
#define GPT_HEADER_MIN_SIZE     92u
#define GPT_ENTRY_MIN_SIZE      128u

struct cybert_gpt_header {
    uint64_t signature;
    uint32_t revision;
    uint32_t header_size;
    uint32_t header_crc32;
    uint32_t reserved;
    uint64_t my_lba;
    uint64_t alternate_lba;
    uint64_t first_usable_lba;
    uint64_t last_usable_lba;
    uint8_t  disk_guid[16];
    uint64_t part_entries_lba;
    uint32_t num_part_entries;
    uint32_t part_entry_size;
    uint32_t part_array_crc32;
} __attribute__((packed));

struct cybert_gpt_partition {
    uint64_t first_lba;
    uint64_t last_lba;
    uint32_t valid;
};

uint32_t cybert_crc32(const void *data, size_t len);

/* Validate GPT header + partition array CRC32 and look up ASCII name (e.g. "darwin"). */
int cybert_gpt_find_partition(const void *header_buf, size_t header_buf_len,
                              const void *entries_buf, size_t entries_buf_len,
                              const char *ascii_name,
                              struct cybert_gpt_partition *out);

/* Returns 1 iff [lba, lba + blocks - 1] lies strictly inside the validated partition. */
int cybert_gpt_write_allowed(const struct cybert_gpt_partition *part,
                             uint64_t lba, uint64_t blocks);

#endif /* CYBERT_GPT_H */
