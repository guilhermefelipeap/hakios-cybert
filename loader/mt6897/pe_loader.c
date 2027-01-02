/*
 * pe_loader.c — Minimal freestanding PE32+ AArch64 loader with DIR64 relocs.
 */
#include "pe_loader.h"

#define PE_DOS_MAGIC        0x5a4du     /* "MZ" */
#define PE_NT_MAGIC         0x00004550u /* "PE\0\0" */
#define PE_MACHINE_ARM64    0xaa64u
#define PE_OPT_MAGIC_PE32P  0x020bu
#define PE_DIR_BASERELOC    5u
#define PE_REL_ABSOLUTE     0u
#define PE_REL_DIR64        10u

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint64_t rd64(const uint8_t *p)
{
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

static void wr64(uint8_t *p, uint64_t v)
{
    for (unsigned i = 0; i < 8u; i++)
        p[i] = (uint8_t)(v >> (i * 8u));
}

static void mem_zero(uint8_t *dst, size_t n)
{
    for (size_t i = 0; i < n; i++)
        dst[i] = 0u;
}

static void mem_copy(uint8_t *dst, const uint8_t *src, size_t n)
{
    for (size_t i = 0; i < n; i++)
        dst[i] = src[i];
}

int pe_load_aarch64(const void *pe_raw, size_t pe_len,
                    uint64_t target_base, struct pe_loaded_image *out)
{
    if (!pe_raw || !out || pe_len < 0x100u)
        return -1;

    const uint8_t *b = (const uint8_t *)pe_raw;
    if (rd16(b) != PE_DOS_MAGIC)
        return -2;

    uint32_t pe_off = rd32(b + 0x3cu);
    if (pe_off > pe_len - 24u || rd32(b + pe_off) != PE_NT_MAGIC)
        return -3;

    const uint8_t *coff = b + pe_off + 4u;
    uint16_t machine = rd16(coff + 0u);
    uint16_t nsec = rd16(coff + 2u);
    uint16_t opt_sz = rd16(coff + 16u);
    if (machine != PE_MACHINE_ARM64 || opt_sz < 112u)
        return -4;

    const uint8_t *opt = coff + 20u;
    if ((size_t)(opt - b) + opt_sz > pe_len)
        return -5;
    if (rd16(opt + 0u) != PE_OPT_MAGIC_PE32P)
        return -6;

    uint32_t entry_rva = rd32(opt + 16u);
    uint64_t pref_base = rd64(opt + 24u);
    uint32_t img_size = rd32(opt + 56u);
    uint32_t hdr_size = rd32(opt + 60u);
    uint32_t num_rvas = rd32(opt + 108u);

    if (img_size == 0u || img_size > 0x02000000u || hdr_size > pe_len || hdr_size > img_size)
        return -7;

    uint64_t load_base = target_base ? target_base : pref_base;
    if (load_base == 0ULL || (load_base & 0xfffULL) != 0ULL)
        return -8;

    uint8_t *dst = (uint8_t *)(uintptr_t)load_base;
    mem_zero(dst, img_size);
    mem_copy(dst, b, hdr_size);

    /* Copy sections */
    const uint8_t *sec = opt + opt_sz;
    if ((size_t)(sec - b) + (size_t)nsec * 40u > pe_len)
        return -9;

    for (uint16_t i = 0; i < nsec; i++) {
        const uint8_t *sh = sec + (size_t)i * 40u;
        uint32_t vaddr = rd32(sh + 12u);
        uint32_t rsize = rd32(sh + 16u);
        uint32_t roff = rd32(sh + 20u);
        if (rsize == 0u)
            continue;
        if (roff > pe_len || rsize > pe_len - roff)
            return -10;
        if (vaddr > img_size || rsize > img_size - vaddr)
            return -11;
        mem_copy(dst + vaddr, b + roff, rsize);
    }

    /* Apply DIR64 base relocations if load_base != pref_base */
    int64_t delta = (int64_t)(load_base - pref_base);
    if (delta != 0 && num_rvas > PE_DIR_BASERELOC) {
        const uint8_t *dd = opt + 112u + PE_DIR_BASERELOC * 8u;
        uint32_t rel_rva = rd32(dd + 0u);
        uint32_t rel_sz = rd32(dd + 4u);
        if (rel_rva != 0u && rel_sz >= 8u && rel_rva + rel_sz <= img_size) {
            uint32_t pos = 0u;
            while (pos + 8u <= rel_sz) {
                uint32_t page_rva = rd32(dst + rel_rva + pos);
                uint32_t blk_sz = rd32(dst + rel_rva + pos + 4u);
                if (blk_sz < 8u || pos + blk_sz > rel_sz)
                    break;
                uint32_t count = (blk_sz - 8u) / 2u;
                for (uint32_t j = 0; j < count; j++) {
                    uint16_t ent = rd16(dst + rel_rva + pos + 8u + j * 2u);
                    uint16_t rtype = ent >> 12;
                    uint16_t roff = ent & 0x0fffu;
                    if (rtype == PE_REL_ABSOLUTE)
                        continue;
                    if (rtype == PE_REL_DIR64) {
                        uint32_t patch_rva = page_rva + roff;
                        if (patch_rva + 8u <= img_size) {
                            uint64_t orig = rd64(dst + patch_rva);
                            wr64(dst + patch_rva, orig + (uint64_t)delta);
                        }
                    }
                }
                pos += blk_sz;
            }
        }
    }

#ifdef __aarch64__
    __asm__ volatile("dsb sy; ic iallu; dsb sy; isb" ::: "memory");
#endif

    out->image_base = load_base;
    out->image_size = img_size;
    out->entry_point = load_base + entry_rva;
    return 0;
}
