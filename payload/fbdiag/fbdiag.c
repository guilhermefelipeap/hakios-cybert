/*
 * fbdiag.c — Minimal Phase 2 read-only diagnostic payload for cybert (MT6897).
 *
 * Captures CPU/EL/timer/FDT state into a structured text buffer and exits
 * cleanly back to Android via PSCI SYSTEM_RESET (with TOPRGU fallback).
 *
 * NOT RUN ON A PHONE.
 */

#include <stdint.h>
#include <stddef.h>

#define PSCI_SYSTEM_RESET       0x84000009ULL

/* MT6897 SoC addresses from boards/cybert/soc.dtsi & docs/LOADER-STUDY.md */
#define MT6897_GICR_BASE        0x0c440000ULL
#define MT6897_GICR_TYPER_OFF   0x0008ULL
#define MT6897_TOPRGU_BASE      0x1c00a000ULL
#define TOPRGU_WDT_MODE         0x0000ULL
#define TOPRGU_WDT_SWRST        0x0014ULL
#define TOPRGU_MODE_KEY         0x22000000U
#define TOPRGU_SWRST_KEY        0x1209U

#define FDT_MAGIC_BE            0xd00dfeedU

extern uint64_t psci_smc(uint64_t fid, uint64_t a1, uint64_t a2, uint64_t a3);

struct fbdiag_report {
    uint32_t magic;
    uint32_t version;
    uint64_t current_el;
    uint64_t sctlr;
    uint64_t mpidr;
    uint64_t midr;
    uint64_t cntfrq;
    uint64_t fdt_ptr;
    uint32_t fdt_magic;
    uint32_t fdt_totalsize;
    uint32_t fdt_version;
    uint32_t gicr_probed;
    uint64_t gicr_typer;
    char text[1024];
};

static struct fbdiag_report g_report;

static inline uint32_t bswap32(uint32_t v)
{
    return ((v & 0x000000ffU) << 24) |
           ((v & 0x0000ff00U) << 8)  |
           ((v & 0x00ff0000U) >> 8)  |
           ((v & 0xff000000U) >> 24);
}

static inline uint64_t read_current_el(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(v));
    return (v >> 2) & 0x3ULL;
}

static inline uint64_t read_sctlr_for_el(uint64_t el)
{
    uint64_t v = 0;
    if (el == 2) {
        __asm__ volatile("mrs %0, sctlr_el2" : "=r"(v));
    } else if (el == 1) {
        __asm__ volatile("mrs %0, sctlr_el1" : "=r"(v));
    }
    return v;
}

static inline uint64_t read_mpidr(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, mpidr_el1" : "=r"(v));
    return v;
}

static inline uint64_t read_midr(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, midr_el1" : "=r"(v));
    return v;
}

static inline uint64_t read_cntfrq(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
}

static size_t append_str(char *dst, size_t cap, size_t pos, const char *s)
{
    while (*s && pos + 1 < cap) {
        dst[pos++] = *s++;
    }
    dst[pos] = '\0';
    return pos;
}

static size_t append_hex64(char *dst, size_t cap, size_t pos, uint64_t v)
{
    static const char hex[] = "0123456789abcdef";
    pos = append_str(dst, cap, pos, "0x");
    for (int shift = 60; shift >= 0; shift -= 4) {
        if (pos + 1 >= cap)
            break;
        dst[pos++] = hex[(v >> shift) & 0xfU];
    }
    dst[pos] = '\0';
    return pos;
}

static void format_report(struct fbdiag_report *r)
{
    size_t p = 0;
    const size_t cap = sizeof(r->text);

    p = append_str(r->text, cap, p, "HakiOS cybert fbdiag v1\n");
    p = append_str(r->text, cap, p, "EL=");
    p = append_hex64(r->text, cap, p, r->current_el);
    p = append_str(r->text, cap, p, " SCTLR=");
    p = append_hex64(r->text, cap, p, r->sctlr);
    p = append_str(r->text, cap, p, "\nMPIDR=");
    p = append_hex64(r->text, cap, p, r->mpidr);
    p = append_str(r->text, cap, p, " MIDR=");
    p = append_hex64(r->text, cap, p, r->midr);
    p = append_str(r->text, cap, p, "\nCNTFRQ=");
    p = append_hex64(r->text, cap, p, r->cntfrq);
    p = append_str(r->text, cap, p, "\nFDT=");
    p = append_hex64(r->text, cap, p, r->fdt_ptr);
    p = append_str(r->text, cap, p, " MAGIC=");
    p = append_hex64(r->text, cap, p, r->fdt_magic);
    p = append_str(r->text, cap, p, " SIZE=");
    p = append_hex64(r->text, cap, p, r->fdt_totalsize);
    p = append_str(r->text, cap, p, "\nGICR_TYPER=");
    p = append_hex64(r->text, cap, p, r->gicr_typer);
    p = append_str(r->text, cap, p, "\n");
}

static void toprgu_fallback_reset(void)
{
    volatile uint32_t *mode  = (volatile uint32_t *)(MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE);
    volatile uint32_t *swrst = (volatile uint32_t *)(MT6897_TOPRGU_BASE + TOPRGU_WDT_SWRST);

    /* Keep preloader's known-safe mode pattern (0x2200007d) and trigger swrst */
    *mode = TOPRGU_MODE_KEY | 0x007dU;
    __asm__ volatile("dsb sy; isb");
    *swrst = TOPRGU_SWRST_KEY;
    __asm__ volatile("dsb sy; isb");
}

void fbdiag_main(uint64_t fdt_ptr)
{
    g_report.magic = 0x46424447U; /* "FBDG" */
    g_report.version = 1U;
    g_report.current_el = read_current_el();
    g_report.sctlr = read_sctlr_for_el(g_report.current_el);
    g_report.mpidr = read_mpidr();
    g_report.midr = read_midr();
    g_report.cntfrq = read_cntfrq();
    g_report.fdt_ptr = fdt_ptr;

    if (fdt_ptr != 0 && (fdt_ptr & 0x3ULL) == 0) {
        const volatile uint32_t *hdr = (const volatile uint32_t *)fdt_ptr;
        uint32_t magic = bswap32(hdr[0]);
        g_report.fdt_magic = magic;
        if (magic == FDT_MAGIC_BE) {
            g_report.fdt_totalsize = bswap32(hdr[1]);
            g_report.fdt_version = bswap32(hdr[5]);
        }
    }

#ifdef FBDIAG_PROBE_GICR
    g_report.gicr_probed = 1U;
    g_report.gicr_typer = *(const volatile uint64_t *)(MT6897_GICR_BASE + MT6897_GICR_TYPER_OFF);
#else
    g_report.gicr_probed = 0U;
    g_report.gicr_typer = 0ULL;
#endif

    format_report(&g_report);

    /*
     * TODO (before first hardware run):
     * 1. Walk FDT reserved-memory / chosen nodes to locate live framebuffer
     *    and pstore/mrdump log region without hardcoding addresses.
     * 2. Render g_report.text to framebuffer (if GOP/mtkfb address is mapped)
     *    and flush to pstore/ramoops with clean cache maintenance (dc cvac).
     */

    /* Auto-return to Android: PSCI SYSTEM_RESET first, TOPRGU as fallback */
    (void)psci_smc(PSCI_SYSTEM_RESET, 0, 0, 0);
    toprgu_fallback_reset();
}
