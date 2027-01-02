/*
 * Host unit tests for fdt_mini and fb_console.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../fdt_mini.h"
#include "../fb_console.h"

static void put_be32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)(v);
}

static void put_be64(uint8_t *p, uint64_t v)
{
    put_be32(p, (uint32_t)(v >> 32));
    put_be32(p + 4, (uint32_t)(v));
}

struct fdt_builder {
    uint8_t sbuf[1024];
    size_t slen;
    char strbuf[256];
    size_t strlen_used;
};

static uint32_t add_str(struct fdt_builder *b, const char *s)
{
    uint32_t off = (uint32_t)b->strlen_used;
    size_t n = strlen(s) + 1;
    memcpy(b->strbuf + off, s, n);
    b->strlen_used += n;
    return off;
}

static void emit_u32(struct fdt_builder *b, uint32_t v)
{
    put_be32(b->sbuf + b->slen, v);
    b->slen += 4;
}

static void begin_node(struct fdt_builder *b, const char *name)
{
    emit_u32(b, 1U);
    size_t n = strlen(name) + 1;
    memcpy(b->sbuf + b->slen, name, n);
    b->slen += n;
    while (b->slen & 3U)
        b->sbuf[b->slen++] = 0;
}

static void end_node(struct fdt_builder *b)
{
    emit_u32(b, 2U);
}

static void emit_prop(struct fdt_builder *b, const char *name, const void *val, uint32_t len)
{
    uint32_t off = add_str(b, name);
    emit_u32(b, 3U);
    emit_u32(b, len);
    emit_u32(b, off);
    memcpy(b->sbuf + b->slen, val, len);
    b->slen += len;
    while (b->slen & 3U)
        b->sbuf[b->slen++] = 0;
}

static void test_fdt_mini(void)
{
    struct fdt_builder b;
    memset(&b, 0, sizeof(b));

    uint8_t cells2[4];
    put_be32(cells2, 2);

    begin_node(&b, "");
    emit_prop(&b, "#address-cells", cells2, 4);
    emit_prop(&b, "#size-cells", cells2, 4);

    begin_node(&b, "chosen");
    const char *ba = "bootopt=64S3,32N2,64N2";
    emit_prop(&b, "bootargs", ba, (uint32_t)strlen(ba) + 1);
    end_node(&b);

    begin_node(&b, "memory@40000000");
    uint8_t memreg[16];
    put_be64(memreg, 0x40000000ULL);
    put_be64(memreg + 8, 0x300000000ULL);
    emit_prop(&b, "reg", memreg, 16);
    end_node(&b);

    begin_node(&b, "reserved-memory");
    emit_prop(&b, "#address-cells", cells2, 4);
    emit_prop(&b, "#size-cells", cells2, 4);
    begin_node(&b, "ramoops@7f000000");
    uint8_t preg[16];
    put_be64(preg, 0x7f000000ULL);
    put_be64(preg + 8, 0x80000ULL);
    emit_prop(&b, "reg", preg, 16);
    end_node(&b);
    begin_node(&b, "vendor@a0000001");
    uint8_t vendor[32];
    put_be64(vendor, 0xa0000001ULL);
    put_be64(vendor + 8, 0x1000);
    put_be64(vendor + 16, 0x180000000ULL);
    put_be64(vendor + 24, 0x2000);
    emit_prop(&b, "reg", vendor, sizeof(vendor));
    end_node(&b);
    end_node(&b);

    begin_node(&b, "framebuffer@7e000000");
    const char *compat = "simple-framebuffer";
    emit_prop(&b, "compatible", compat, (uint32_t)strlen(compat) + 1);
    uint8_t fbreg[16];
    put_be64(fbreg, 0x7e000000ULL);
    put_be64(fbreg + 8, 0x1000000ULL);
    emit_prop(&b, "reg", fbreg, 16);
    uint8_t w[4], h[4], st[4];
    put_be32(w, 1220);
    put_be32(h, 2712);
    put_be32(st, 1220 * 4);
    emit_prop(&b, "width", w, 4);
    emit_prop(&b, "height", h, 4);
    emit_prop(&b, "stride", st, 4);
    end_node(&b);

    end_node(&b);
    emit_u32(&b, 9U); /* FDT_END */

    uint8_t blob[2048];
    memset(blob, 0, sizeof(blob));
    uint32_t off_struct = 72U;
    put_be32(blob + 16, 40);
    put_be64(blob + 40, 0x91000000);
    put_be64(blob + 48, 0x1234);
    uint32_t off_strings = off_struct + (uint32_t)b.slen;
    uint32_t total = off_strings + (uint32_t)b.strlen_used;

    put_be32(blob + 0, FDT_MAGIC);
    put_be32(blob + 4, total);
    put_be32(blob + 8, off_struct);
    put_be32(blob + 12, off_strings);
    put_be32(blob + 20, 17U);
    put_be32(blob + 36, (uint32_t)b.slen);
    memcpy(blob + off_struct, b.sbuf, b.slen);
    memcpy(blob + off_strings, b.strbuf, b.strlen_used);

    struct fdt_summary s;
    assert(fdt_mini_parse(blob, &s) == 0);
    assert(s.valid == 1);
    assert(!s.reserved.incomplete && s.reserved.count == 4);
    assert(s.reserved.ranges[0].end == 0x91002000);
    assert(fdt_can_stage(&s, 0x50000000, 0x2000000));
    assert(!fdt_can_stage(&s, 0x90fff000, 0x2000));
    assert(!fdt_can_stage(&s, 0x7e000000, 0x1000));
    assert(!fdt_can_stage(&s, 0x340000000ULL, 1));
    assert(!fdt_can_stage(&s, UINT64_MAX, 2));
    assert(s.reserved.ranges[2].start == 0xa0000000);
    assert(s.reserved.ranges[2].end == 0xa0002000);
    assert(s.reserved.ranges[3].start == 0x180000000ULL);
    assert(s.totalsize == total);
    assert(strcmp(s.bootargs, "bootopt=64S3,32N2,64N2") == 0);
    assert(s.memory.found == 1);
    assert(s.memory.base == 0x40000000ULL);
    assert(s.memory.size == 0x300000000ULL);
    assert(s.pstore.found == 1);
    assert(s.pstore.base == 0x7f000000ULL);
    assert(s.pstore.size == 0x80000ULL);
    assert(s.fb.found == 1);
    assert(s.fb.base == 0x7e000000ULL);
    assert(s.fb.width == 1220U);
    assert(s.fb.height == 2712U);
    assert(s.fb.stride == 1220U * 4U);

    put_be64(blob + 48, UINT64_MAX);
    assert(!fdt_mini_parse(blob, &s) && s.reserved.incomplete);
    /* A valid header alone cannot establish that parsing finished. */
    put_be32(blob + 36, (uint32_t)b.slen - 4);
    assert(fdt_mini_parse(blob, &s) == -1 && !s.valid);
    put_be32(blob + 36, (uint32_t)b.slen);
    /* Reject bad magic */
    blob[0] = 0x00;
    assert(fdt_mini_parse(blob, &s) == -1);

    /* Test MediaTek LK /chosen/atag,videolfb-fb_base_{l,h} fallback */
    memset(&b, 0, sizeof(b));
    begin_node(&b, "");
    begin_node(&b, "chosen");
    uint8_t fblo[4], fbhi[4], vram[4];
    put_be32(fblo, 0x7e000000u);
    put_be32(fbhi, 0x00000001u);
    put_be32(vram, 0x01800000u);
    emit_prop(&b, "atag,videolfb-fb_base_l", fblo, 4);
    emit_prop(&b, "atag,videolfb-fb_base_h", fbhi, 4);
    emit_prop(&b, "atag,videolfb-vramSize", vram, 4);
    end_node(&b);
    end_node(&b);
    emit_u32(&b, 9U);

    memset(blob, 0, sizeof(blob));
    off_struct = 40U;
    off_strings = off_struct + (uint32_t)b.slen;
    total = off_strings + (uint32_t)b.strlen_used;
    put_be32(blob + 0, FDT_MAGIC);
    put_be32(blob + 4, total);
    put_be32(blob + 8, off_struct);
    put_be32(blob + 12, off_strings);
    put_be32(blob + 20, 17U);
    put_be32(blob + 36, (uint32_t)b.slen);
    memcpy(blob + off_struct, b.sbuf, b.slen);
    memcpy(blob + off_strings, b.strbuf, b.strlen_used);

    assert(fdt_mini_parse(blob, &s) == 0);
    assert(s.fb.found == 1);
    assert(s.fb.base == 0x17e000000ULL);
    assert(s.fb.size == 0x01800000ULL);
    assert(s.fb.width == 1220U && s.fb.height == 2712U && s.fb.stride == 1248U * 4U);
}

static void test_fb_console(void)
{
    static uint32_t buf[64 * 64];
    struct fb_console fb;
    assert(fb_console_init(&fb, buf, 64, 64, 64 * 4, 1) == 0);
    fb_console_clear(&fb);
    assert(buf[0] == fb.bg_color);
    fb_console_puts(&fb, "EL=0x1\nOK");

    int fg_count = 0;
    for (int i = 0; i < 64 * 64; i++) {
        if (buf[i] == fb.fg_color)
            fg_count++;
    }
    assert(fg_count > 20);
}

int main(void)
{
    test_fdt_mini();
    test_fb_console();
    printf("fbdiag host unit tests OK\n");
    return 0;
}
