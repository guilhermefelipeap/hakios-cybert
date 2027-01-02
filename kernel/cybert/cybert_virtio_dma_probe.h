/*
 * cybert_virtio_dma_probe.h — Freestanding VirtIO read-only DMA transfer
 * and byte-exact content verifier for QEMU virt bring-up.
 *
 * Scope: callback-driven transfer/content verifier. The host callback is not
 * device DMA. A guest integration must independently verify device completion.
 */
#ifndef CYBERT_VIRTIO_DMA_PROBE_H
#define CYBERT_VIRTIO_DMA_PROBE_H

#include <stdint.h>
#include <stddef.h>

#define CYBERT_VDMA_SEED          0x435942455254444DULL /* "CYBERTDM" */
#define CYBERT_VDMA_FRAME_BYTES   13549568ULL           /* 827 * 16 KiB */
#define CYBERT_VDMA_CHUNK_BYTES   (64u * 1024u)         /* matches virtio_blk BLK_MAX_XFER */
#define CYBERT_VDMA_SUBPAGE_BYTES 4096u
#define CYBERT_VDMA_POISON_BYTE   0xA5u

static inline uint64_t cybert_vdma_mix64(uint64_t x)
{
    x += 0x9E3779B97F4A7C15ULL;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
    return x ^ (x >> 31);
}

static inline uint64_t cybert_vdma_expected_word(uint64_t byte_offset, uint64_t seed)
{
    return cybert_vdma_mix64(seed ^ (byte_offset >> 3));
}

struct cybert_vdma_stats {
    uint64_t bytes_transferred;
    uint32_t chunks;
    uint32_t subpages_4k;
    uint32_t buffers_completed;
    uint32_t buffers_freed;
    uint64_t first_mismatch_off;
    int      mismatch_found;
};

/* Callback reads `len` bytes from `src_offset` into caller buffer `dst`.
 * Must return 0 on completion or negative errno on failure. */
typedef int (*cybert_vdma_read_fn)(void *ctx, uint64_t src_offset, void *dst, size_t len);

/* Fill buffer with poison byte, read via DMA in <= 64 KiB chunks, verify
 * every 8-byte little-endian word matches mix64(seed ^ (off >> 3)). */
static inline int cybert_vdma_run_buffer(
    cybert_vdma_read_fn read_fn,
    void *ctx,
    uint8_t *buf,
    size_t buf_bytes,
    uint64_t src_base_offset,
    uint64_t seed,
    struct cybert_vdma_stats *stats)
{
    if (!read_fn || !buf || !stats || buf_bytes == 0 || (buf_bytes & 4095u) != 0 ||
        (src_base_offset & 511u) != 0 || buf_bytes > UINT64_MAX - src_base_offset)
        return -1;

    /* Poison entire buffer before DMA so any untouched byte is caught. */
    for (size_t i = 0; i < buf_bytes; i++)
        buf[i] = CYBERT_VDMA_POISON_BYTE;

    size_t done = 0;
    while (done < buf_bytes) {
        size_t chunk = buf_bytes - done;
        if (chunk > CYBERT_VDMA_CHUNK_BYTES)
            chunk = CYBERT_VDMA_CHUNK_BYTES;
        int rc = read_fn(ctx, src_base_offset + done, buf + done, chunk);
        if (rc != 0)
            return rc;
        stats->bytes_transferred += chunk;
        stats->chunks++;
        done += chunk;
    }

    /* Verify every 8-byte little-endian word across all 4 KiB subpages. */
    const size_t words = buf_bytes / 8u;
    for (size_t i = 0; i < words; i++) {
        uint64_t off = src_base_offset + (uint64_t)i * 8u;
        const uint8_t *p = buf + i * 8u;
        uint64_t got = (uint64_t)p[0]
                     | ((uint64_t)p[1] << 8)
                     | ((uint64_t)p[2] << 16)
                     | ((uint64_t)p[3] << 24)
                     | ((uint64_t)p[4] << 32)
                     | ((uint64_t)p[5] << 40)
                     | ((uint64_t)p[6] << 48)
                     | ((uint64_t)p[7] << 56);
        uint64_t exp = cybert_vdma_expected_word(off, seed);
        if (got != exp) {
            stats->mismatch_found = 1;
            stats->first_mismatch_off = off;
            return -2;
        }
    }

    stats->subpages_4k += (uint32_t)(buf_bytes / CYBERT_VDMA_SUBPAGE_BYTES);
    stats->buffers_completed++;
    return 0;
}

#endif /* CYBERT_VIRTIO_DMA_PROBE_H */
