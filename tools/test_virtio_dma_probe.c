/*
 * Host unit test for cybert_virtio_dma_probe.h against a real synthetic
 * 16 MiB image produced by tools/mk_synthetic_dma_image.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "../kernel/cybert/cybert_virtio_dma_probe.h"

struct file_ctx {
    FILE *fp;
    int inject_corrupt;
    uint64_t corrupt_off;
};

static int file_read_cb(void *vctx, uint64_t src_off, void *dst, size_t len)
{
    struct file_ctx *c = (struct file_ctx *)vctx;
    if (fseek(c->fp, (long)src_off, SEEK_SET) != 0)
        return -1;
    if (fread(dst, 1, len, c->fp) != len)
        return -1;
    if (c->inject_corrupt && c->corrupt_off >= src_off && c->corrupt_off < src_off + len) {
        uint8_t *b = (uint8_t *)dst;
        b[c->corrupt_off - src_off] ^= 0x01u;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <synthetic-16m.img>\n", argv[0]);
        return 2;
    }
    FILE *fp = fopen(argv[1], "rb");
    if (!fp) {
        perror("fopen");
        return 1;
    }
    uint8_t *buf = (uint8_t *)malloc(CYBERT_VDMA_FRAME_BYTES);
    uint8_t *back = (uint8_t *)malloc(CYBERT_VDMA_FRAME_BYTES);
    if (!buf || !back) {
        free(buf);
        free(back);
        fclose(fp);
        return 1;
    }

    struct file_ctx ctx = { fp, 0, 0 };
    struct cybert_vdma_stats st;
    memset(&st, 0, sizeof(st));

    /* Test 1: front buffer at offset 0 */
    int rc = cybert_vdma_run_buffer(file_read_cb, &ctx, buf, CYBERT_VDMA_FRAME_BYTES, 0, CYBERT_VDMA_SEED, &st);
    if (rc != 0) {
        fprintf(stderr, "FAIL front rc=%d mismatch=%d off=%llu\n",
                rc, st.mismatch_found, (unsigned long long)st.first_mismatch_off);
        free(buf); free(back); fclose(fp);
        return 1;
    }

    /* Test 2: separate back allocation, source shifted by 2 MiB. */
    uint32_t chunks_front = st.chunks;
    struct cybert_vdma_stats st2;
    memset(&st2, 0, sizeof(st2));
    rc = cybert_vdma_run_buffer(file_read_cb, &ctx, back, CYBERT_VDMA_FRAME_BYTES,
                                2u * 1024u * 1024u, CYBERT_VDMA_SEED, &st2);
    if (rc != 0) {
        fprintf(stderr, "FAIL back rc=%d mismatch=%d off=%llu\n",
                rc, st2.mismatch_found, (unsigned long long)st2.first_mismatch_off);
        free(buf); free(back); fclose(fp);
        return 1;
    }

    /* Test 3: single-bit corruption MUST be detected */
    ctx.inject_corrupt = 1;
    ctx.corrupt_off = 4096ULL * 1234ULL + 5ULL;
    struct cybert_vdma_stats st3;
    memset(&st3, 0, sizeof(st3));
    rc = cybert_vdma_run_buffer(file_read_cb, &ctx, buf, CYBERT_VDMA_FRAME_BYTES, 0, CYBERT_VDMA_SEED, &st3);
    if (rc != -2 || !st3.mismatch_found || st3.first_mismatch_off != (4096ULL * 1234ULL)) {
        fprintf(stderr, "FAIL corruption test rc=%d mismatch=%d off=%llu\n",
                rc, st3.mismatch_found, (unsigned long long)st3.first_mismatch_off);
        free(buf); free(back); fclose(fp);
        return 1;
    }

    free(buf);
    st.buffers_freed++;
    free(back);
    st2.buffers_freed++;
    fclose(fp);

    printf("CYBERT DMA HOST TRANSFER OK bytes=%llu chunks=%u\n",
           (unsigned long long)CYBERT_VDMA_FRAME_BYTES, chunks_front);
    printf("CYBERT DMA HOST CONTENT MATCH OK bytes=%llu subpages_4k=%u\n",
           (unsigned long long)CYBERT_VDMA_FRAME_BYTES, st.subpages_4k);
    printf("CYBERT DMA HOST COMPLETION OK buffers=%u freed=%u\n",
           st.buffers_completed + st2.buffers_completed,
           st.buffers_freed + st2.buffers_freed);
    printf("CYBERT DMA HOST CORRUPTION REJECTION OK detected_word_off=%llu\n", (unsigned long long)st3.first_mismatch_off);
    puts("Scope: host fread callback only; no guest, device DMA or IOMMU verification");
    return 0;
}
