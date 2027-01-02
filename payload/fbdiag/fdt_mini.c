/*
 * fdt_mini.c — Minimal freestanding FDT walker (zero libc dependencies).
 */
#include "fdt_mini.h"

#define FDT_BEGIN_NODE  1U
#define FDT_END_NODE    2U
#define FDT_PROP        3U
#define FDT_NOP         4U
#define FDT_END         9U

static uint32_t be32(const uint8_t *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8)  |
           ((uint32_t)p[3]);
}

static uint64_t be64(const uint8_t *p)
{
    return ((uint64_t)be32(p) << 32) | (uint64_t)be32(p + 4);
}

static void zero_mem(void *dst, size_t n)
{
    uint8_t *p = (uint8_t *)dst;
    for (size_t i = 0; i < n; i++)
        p[i] = 0;
}

static int str_eq(const char *a, const char *b)
{
    while (*a && *b) {
        if (*a != *b)
            return 0;
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

static int str_starts_with(const char *s, const char *prefix)
{
    while (*prefix) {
        if (*s != *prefix)
            return 0;
        s++;
        prefix++;
    }
    return 1;
}

static int str_contains(const char *hay, const char *needle)
{
    if (!*needle)
        return 1;
    for (size_t i = 0; hay[i]; i++) {
        size_t j = 0;
        while (needle[j] && hay[i + j] == needle[j])
            j++;
        if (!needle[j])
            return 1;
    }
    return 0;
}

static int read_reg_pair(const uint8_t *val, uint32_t len, uint32_t addr_cells,
                         uint32_t size_cells, uint64_t *base, uint64_t *size)
{
    uint32_t need = (addr_cells + size_cells) * 4U;
    if (len < need || (addr_cells != 1 && addr_cells != 2) ||
        (size_cells != 1 && size_cells != 2))
        return -1;

    if (addr_cells == 2)
        *base = be64(val);
    else
        *base = be32(val);

    val += addr_cells * 4U;
    if (size_cells == 2)
        *size = be64(val);
    else
        *size = be32(val);
    return 0;
}

enum node_kind {
    NODE_OTHER = 0,
    NODE_ROOT,
    NODE_CHOSEN,
    NODE_MEMORY,
    NODE_RESERVED_MEM,
    NODE_PSTORE_CANDIDATE,
    NODE_FB_CANDIDATE
};

static void reserve(struct fdt_reservations *r, uint64_t base, uint64_t size)
{
    if (!size || r->count >= FDT_MAX_RESERVED || size > UINT64_MAX - base ||
        base + size > UINT64_MAX - 4095) {
        r->incomplete = 1;
        return;
    }
    r->ranges[r->count].start = base & ~4095ULL;
    r->ranges[r->count++].end = (base + size + 4095) & ~4095ULL;
}

int fdt_mini_parse(const void *fdt, struct fdt_summary *out)
{
    zero_mem(out, sizeof(*out));
    if (!fdt)
        return -1;

    const uint8_t *b = (const uint8_t *)fdt;
    uint32_t magic = be32(b + 0);
    if (magic != FDT_MAGIC)
        return -1;

    uint32_t totalsize = be32(b + 4);
    uint32_t off_struct = be32(b + 8);
    uint32_t off_strings = be32(b + 12);
    uint32_t version = be32(b + 20);
    uint32_t size_struct = be32(b + 36);

    if (totalsize < 40U || off_struct >= totalsize || off_strings >= totalsize)
        return -1;
    if (!size_struct || size_struct > totalsize - off_struct)
        return -1;

    uint32_t pos = be32(b + 16);
    if (pos < 40 || (pos & 7))
        out->reserved.incomplete = 1;
    else {
        for (;;) {
            if (pos > off_struct || off_struct - pos < 16) {
                out->reserved.incomplete = 1;
                break;
            }
            uint64_t base = be64(b + pos), size = be64(b + pos + 8);
            if (!base && !size)
                break;
            reserve(&out->reserved, base, size);
            pos += 16;
        }
    }

    out->totalsize = totalsize;
    out->version = version;

    const uint8_t *p = b + off_struct;
    const uint8_t *end = p + size_struct;
    const char *strings = (const char *)(b + off_strings);
    uint32_t strings_max = totalsize - off_strings;

    enum node_kind stack[16];
    uint32_t addr_cells[16];
    uint32_t size_cells[16];
    int depth = 0, finished = 0;
    int dynamic = 0, fixed = 0;

    /* Per-node temporary state for simple-framebuffer / pstore */
    uint64_t cur_reg_base = 0, cur_reg_size = 0;
    uint32_t cur_has_reg = 0;
    uint32_t cur_fb_w = 0, cur_fb_h = 0, cur_fb_stride = 0;
    uint32_t cur_is_fb = 0, cur_is_pstore = 0;
    uint32_t mtk_fb_lo = 0, mtk_fb_hi = 0, mtk_fb_vram = 0, mtk_fb_seen = 0;

    while (p + 4 <= end) {
        uint32_t tok = be32(p);
        p += 4;

        if (tok == FDT_NOP) {
            continue;
        } else if (tok == FDT_END) {
            finished = depth == 0;
            break;
        } else if (tok == FDT_BEGIN_NODE) {
            const char *name = (const char *)p;
            while (p < end && *p != '\0')
                p++;
            if (p >= end)
                break;
            p++; /* skip NUL */
            while (((uintptr_t)(p - b) & 3U) != 0 && p < end)
                p++;

            if (depth < 16) {
                enum node_kind parent = (depth > 0) ? stack[depth - 1] : NODE_OTHER;
                uint32_t ac = (depth > 0) ? addr_cells[depth - 1] : 2U;
                uint32_t sc = (depth > 0) ? size_cells[depth - 1] : 2U;
                enum node_kind kind = NODE_OTHER;

                if (depth == 0) {
                    kind = NODE_ROOT;
                } else if (parent == NODE_ROOT) {
                    if (str_eq(name, "chosen"))
                        kind = NODE_CHOSEN;
                    else if (str_eq(name, "memory") || str_starts_with(name, "memory@"))
                        kind = NODE_MEMORY;
                    else if (str_eq(name, "reserved-memory"))
                        kind = NODE_RESERVED_MEM;
                    else if (str_starts_with(name, "framebuffer"))
                        kind = NODE_FB_CANDIDATE;
                } else if (parent == NODE_RESERVED_MEM) {
                    dynamic = fixed = 0;
                    if (str_contains(name, "ramoops") || str_contains(name, "pstore") ||
                        str_contains(name, "mrdump"))
                        kind = NODE_PSTORE_CANDIDATE;
                } else if (parent == NODE_CHOSEN) {
                    if (str_starts_with(name, "framebuffer"))
                        kind = NODE_FB_CANDIDATE;
                }

                stack[depth] = kind;
                addr_cells[depth] = ac;
                size_cells[depth] = sc;
                cur_reg_base = 0;
                cur_reg_size = 0;
                cur_has_reg = 0;
                cur_fb_w = 0;
                cur_fb_h = 0;
                cur_fb_stride = 0;
                cur_is_fb = (kind == NODE_FB_CANDIDATE);
                cur_is_pstore = (kind == NODE_PSTORE_CANDIDATE);
            }
            depth++;
        } else if (tok == FDT_END_NODE) {
            if (depth <= 0)
                return -1;
            if (depth == 3 && stack[1] == NODE_RESERVED_MEM && dynamic && !fixed)
                out->reserved.incomplete = 1;
            if (depth > 0 && depth <= 16) {
                if (cur_is_pstore && cur_has_reg && !out->pstore.found) {
                    out->pstore.base = cur_reg_base;
                    out->pstore.size = cur_reg_size;
                    out->pstore.found = 1;
                }
                if (cur_is_fb && cur_has_reg && cur_fb_w > 0 && cur_fb_h > 0 && !out->fb.found) {
                    out->fb.base = cur_reg_base;
                    out->fb.size = cur_reg_size;
                    out->fb.width = cur_fb_w;
                    out->fb.height = cur_fb_h;
                    out->fb.stride = cur_fb_stride ? cur_fb_stride : (cur_fb_w * 4U);
                    out->fb.found = 1;
                }
            }
            if (depth > 0)
                depth--;
        } else if (tok == FDT_PROP) {
            if (p + 8 > end)
                break;
            uint32_t plen = be32(p);
            uint32_t nameoff = be32(p + 4);
            p += 8;
            if (plen > (size_t)(end - p) || plen > UINT32_MAX - 3 ||
                ((plen + 3u) & ~3u) > (size_t)(end - p))
                break;
            const uint8_t *val = p;
            p += (plen + 3U) & ~3U;

            if (depth <= 0 || nameoff >= strings_max)
                return -1;
            if (depth > 16)
                continue;
            uint32_t stop = nameoff;
            while (stop < strings_max && strings[stop])
                ++stop;
            if (stop == strings_max)
                return -1;
            const char *pname = strings + nameoff;
            int idx = depth - 1;
            enum node_kind kind = stack[idx];
            uint32_t pac = (idx > 0) ? addr_cells[idx - 1] : 2U;
            uint32_t psc = (idx > 0) ? size_cells[idx - 1] : 2U;

            if (kind == NODE_RESERVED_MEM && str_eq(pname, "ranges") && plen)
                out->reserved.incomplete = 1;
            if (idx == 2 && stack[1] == NODE_RESERVED_MEM) {
                if (str_eq(pname, "size"))
                    dynamic = 1;
                if (str_eq(pname, "reg")) {
                    uint32_t step = (pac + psc) * 4;
                    if (!plen || pac < 1 || pac > 2 || psc < 1 || psc > 2 || plen % step)
                        return -1;
                    for (uint32_t off = 0; off < plen; off += step) {
                        uint64_t base, size;
                        if (read_reg_pair(val + off, step, pac, psc, &base, &size))
                            return -1;
                        reserve(&out->reserved, base, size);
                    }
                    fixed = 1;
                }
            }

            if (str_eq(pname, "#address-cells") && plen == 4) {
                addr_cells[idx] = be32(val);
            } else if (str_eq(pname, "#size-cells") && plen == 4) {
                size_cells[idx] = be32(val);
            } else if (kind == NODE_CHOSEN && str_eq(pname, "bootargs") && plen > 0) {
                size_t n = plen < (sizeof(out->bootargs) - 1) ? plen : (sizeof(out->bootargs) - 1);
                for (size_t i = 0; i < n; i++)
                    out->bootargs[i] = (char)val[i];
                out->bootargs[n] = '\0';
            } else if (kind == NODE_CHOSEN && str_eq(pname, "atag,videolfb-fb_base_l") && plen == 4) {
                mtk_fb_lo = be32(val);
                mtk_fb_seen = 1;
            } else if (kind == NODE_CHOSEN && str_eq(pname, "atag,videolfb-fb_base_h") && plen == 4) {
                mtk_fb_hi = be32(val);
            } else if (kind == NODE_CHOSEN && str_eq(pname, "atag,videolfb-vramSize") && plen == 4) {
                mtk_fb_vram = be32(val);
            } else if (kind == NODE_MEMORY && str_eq(pname, "reg") && !out->memory.found) {
                uint64_t rb = 0, rs = 0;
                if (read_reg_pair(val, plen, pac, psc, &rb, &rs) == 0 && rs > 0) {
                    out->memory.base = rb;
                    out->memory.size = rs;
                    out->memory.found = 1;
                }
            } else if (str_eq(pname, "compatible") && plen > 0 && !val[plen-1]) {
                const char *c = (const char *)val;
                if (str_contains(c, "simple-framebuffer"))
                    cur_is_fb = 1;
                if (str_contains(c, "ramoops"))
                    cur_is_pstore = 1;
            } else if (str_eq(pname, "reg")) {
                if (read_reg_pair(val, plen, pac, psc, &cur_reg_base, &cur_reg_size) == 0)
                    cur_has_reg = 1;
            } else if (str_eq(pname, "width") && plen == 4) {
                cur_fb_w = be32(val);
            } else if (str_eq(pname, "height") && plen == 4) {
                cur_fb_h = be32(val);
            } else if (str_eq(pname, "stride") && plen == 4) {
                cur_fb_stride = be32(val);
            }
        } else {
            break;
        }
    }

    if (!finished)
        return -1;

    /* Fall back to MediaTek LK /chosen/atag,videolfb-fb_base_{l,h} if no simple-framebuffer.
     * Validate strictly inside MT6897 DRAM [0x40000000, 0x340000000) to avoid aborts. */
    if (!out->fb.found && mtk_fb_seen && (mtk_fb_lo != 0u || mtk_fb_hi != 0u)) {
        uint64_t pa = ((uint64_t)mtk_fb_hi << 32) | (uint64_t)mtk_fb_lo;
        if (pa < 0x40000000ULL || pa >= 0x340000000ULL) {
            /* Try byte-swapped LE32 encoding if LK stored little-endian u32 */
            uint32_t le_lo = ((mtk_fb_lo & 0xffu) << 24) | ((mtk_fb_lo & 0xff00u) << 8) |
                             ((mtk_fb_lo & 0xff0000u) >> 8) | ((mtk_fb_lo & 0xff000000u) >> 24);
            uint32_t le_hi = ((mtk_fb_hi & 0xffu) << 24) | ((mtk_fb_hi & 0xff00u) << 8) |
                             ((mtk_fb_hi & 0xff0000u) >> 8) | ((mtk_fb_hi & 0xff000000u) >> 24);
            uint64_t pa_le = ((uint64_t)le_hi << 32) | (uint64_t)le_lo;
            if (pa_le >= 0x40000000ULL && pa_le < 0x340000000ULL)
                pa = pa_le;
            else
                pa = 0ULL;
        }
        if (pa != 0ULL) {
            out->fb.base = pa;
            out->fb.size = mtk_fb_vram ? (uint64_t)mtk_fb_vram : (1248ULL * 2712ULL * 4ULL);
            out->fb.width = 1220u;
            out->fb.height = 2712u;
            /* MediaTek LK MTK_FB_ALIGNMENT = 32 px -> ALIGN_TO(1220, 32) = 1248 */
            out->fb.stride = 1248u * 4u;
            out->fb.found = 1;
        }
    }

    out->valid = 1;
    return 0;
}
