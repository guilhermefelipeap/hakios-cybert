/*
 * fbdiag.c — Minimal Phase 2 read-only diagnostic payload for cybert (MT6897).
 *
 * Captures CPU/EL/timer/FDT state into a structured text buffer, renders to
 * any FDT-advertised framebuffer (with 5 s hold on device), mirrors to any
 * FDT-advertised pstore/ramoops buffer (with cache clean), and exits cleanly
 * via PSCI SYSTEM_RESET (with TOPRGU fallback on MT6897).
 *
 * Under -DFBDIAG_QEMU_PL011=1 (QEMU virt,gic-version=3 CI emulation):
 *   - Exercises real mt6897_gicv3 on QEMU's emulated GICv3 (0x08000000/0x080a0000)
 *   - Exercises real mt6897_timer (20 ms delay measured via cntpct_el0)
 *   - Renders the live diagnostic report to a 640x360 XRGB8888 framebuffer via
 *     fb_console and saves it via ARM64 semihosting for PNG screenshot verification.
 *
 * NOT RUN ON A PHONE.
 */

#include <stdint.h>
#include <stddef.h>
#include "fdt_mini.h"
#include "fb_console.h"
#include "../../drivers/mt6897_timer.h"
#ifdef FBDIAG_QEMU_PL011
#include "../../drivers/mt6897_gicv3.h"
#else
#include "../../drivers/mt6897_ovl.h"
#endif

#define PSCI_SYSTEM_RESET       0x84000009ULL
#define PSCI_SYSTEM_OFF         0x84000008ULL

/* MT6897 SoC addresses from boards/cybert/soc.dtsi & docs/LOADER-STUDY.md */
#ifndef MT6897_GICR_BASE
#define MT6897_GICR_BASE        0x0c440000ULL
#endif
#define MT6897_GICR_TYPER_OFF   0x0008ULL
#define MT6897_TOPRGU_BASE      0x1c00a000ULL
#define CYBERT_LIVE_RAMOOPS_PA  0x48090000ULL
#define CYBERT_LIVE_RAMOOPS_SZ  0x000e0000ULL
#define TOPRGU_WDT_MODE         0x0000ULL
#define TOPRGU_WDT_SWRST        0x0014ULL
#define TOPRGU_MODE_KEY         0x22000000U
#define TOPRGU_SWRST_KEY        0x1209U

#ifdef FBDIAG_QEMU_PL011
#define QEMU_PL011_BASE         0x09000000ULL
#define PL011_DR                0x000ULL
#define PL011_FR                0x018ULL
#define PL011_FR_TXFF           (1U << 5)
#define QEMU_VIRT_GICD_BASE     0x08000000ULL
#define QEMU_VIRT_GICR_BASE     0x080a0000ULL
#define QEMU_FB_W               640U
#define QEMU_FB_H               360U
static uint32_t g_qemu_fb[QEMU_FB_W * QEMU_FB_H];
#endif

extern uint64_t psci_call(uint64_t fid, uint64_t a1, uint64_t a2, uint64_t a3);

struct fbdiag_report {
    uint32_t magic;
    uint32_t version;
    uint64_t current_el;
    uint64_t sctlr;
    uint64_t mpidr;
    uint64_t midr;
    uint64_t cntfrq;
    uint64_t fdt_ptr;
    uint32_t gicr_probed;
    uint64_t gicr_typer;
    uint64_t ovl_fb_pa;
    uint32_t ovl_w;
    uint32_t ovl_h;
    uint32_t qemu_gic_ok;
    uint32_t qemu_gic_irqs;
    uint64_t qemu_timer_us;
    struct fdt_summary fdt;
    char text[1536];
};

static struct fbdiag_report g_report;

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

static void clean_dcache_range(const void *addr, size_t len)
{
    uintptr_t start = (uintptr_t)addr & ~(uintptr_t)63U;
    uintptr_t end = (uintptr_t)addr + len;
    for (uintptr_t p = start; p < end; p += 64U) {
        __asm__ volatile("dc cvac, %0" :: "r"(p) : "memory");
    }
    __asm__ volatile("dsb sy; isb" ::: "memory");
}

#ifdef FBDIAG_QEMU_PL011
static void qemu_uart_puts(const char *s)
{
    volatile uint32_t *dr = (volatile uint32_t *)(QEMU_PL011_BASE + PL011_DR);
    volatile uint32_t *fr = (volatile uint32_t *)(QEMU_PL011_BASE + PL011_FR);
    while (*s) {
        if (*s == '\n') {
            while (*fr & PL011_FR_TXFF) {}
            *dr = '\r';
        }
        while (*fr & PL011_FR_TXFF) {}
        *dr = (uint32_t)(uint8_t)*s++;
    }
}

static long semihost_call(uint64_t op, const void *arg)
{
    register uint64_t x0 __asm__("x0") = op;
    register uint64_t x1 __asm__("x1") = (uint64_t)(uintptr_t)arg;
    __asm__ volatile("hlt #0xf000" : "+r"(x0) : "r"(x1) : "memory");
    return (long)x0;
}

static void qemu_dump_fb_semihost(const char *path, const void *buf, size_t len)
{
    size_t plen = 0;
    while (path[plen])
        plen++;

    uint64_t open_args[3] = { (uint64_t)(uintptr_t)path, 5ULL /* "wb" */, plen };
    long fd = semihost_call(0x01ULL /* SYS_OPEN */, open_args);
    if (fd < 0)
        return;

    uint64_t write_args[3] = { (uint64_t)fd, (uint64_t)(uintptr_t)buf, len };
    (void)semihost_call(0x05ULL /* SYS_WRITE */, write_args);

    uint64_t close_args[1] = { (uint64_t)fd };
    (void)semihost_call(0x02ULL /* SYS_CLOSE */, close_args);
}
#endif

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

    p = append_str(r->text, cap, p, "HakiOS cybert fbdiag v2\n");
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
    p = append_str(r->text, cap, p, " VALID=");
    p = append_hex64(r->text, cap, p, r->fdt.valid);
    p = append_str(r->text, cap, p, " SIZE=");
    p = append_hex64(r->text, cap, p, r->fdt.totalsize);
    if (r->fdt.memory.found) {
        p = append_str(r->text, cap, p, "\nMEM=");
        p = append_hex64(r->text, cap, p, r->fdt.memory.base);
        p = append_str(r->text, cap, p, " LEN=");
        p = append_hex64(r->text, cap, p, r->fdt.memory.size);
    }
    if (r->fdt.pstore.found) {
        p = append_str(r->text, cap, p, "\nPSTORE=");
        p = append_hex64(r->text, cap, p, r->fdt.pstore.base);
        p = append_str(r->text, cap, p, " LEN=");
        p = append_hex64(r->text, cap, p, r->fdt.pstore.size);
    }
    if (r->fdt.fb.found) {
        p = append_str(r->text, cap, p, "\nFB=");
        p = append_hex64(r->text, cap, p, r->fdt.fb.base);
        p = append_str(r->text, cap, p, " W=");
        p = append_hex64(r->text, cap, p, r->fdt.fb.width);
        p = append_str(r->text, cap, p, " H=");
        p = append_hex64(r->text, cap, p, r->fdt.fb.height);
    }
    if (r->fdt.bootargs[0]) {
        p = append_str(r->text, cap, p, "\nBOOTARGS=");
        p = append_str(r->text, cap, p, r->fdt.bootargs);
    }
    if (r->ovl_fb_pa) {
        p = append_str(r->text, cap, p, "\nOVL_FB=");
        p = append_hex64(r->text, cap, p, r->ovl_fb_pa);
        p = append_str(r->text, cap, p, " W=");
        p = append_hex64(r->text, cap, p, r->ovl_w);
        p = append_str(r->text, cap, p, " H=");
        p = append_hex64(r->text, cap, p, r->ovl_h);
    }
    if (r->qemu_gic_ok) {
        p = append_str(r->text, cap, p, "\nGICV3_INIT=OK MAX_IRQS=");
        p = append_hex64(r->text, cap, p, r->qemu_gic_irqs);
    }
    if (r->qemu_timer_us) {
        p = append_str(r->text, cap, p, "\nTIMER_20MS_US=");
        p = append_hex64(r->text, cap, p, r->qemu_timer_us);
    }
    p = append_str(r->text, cap, p, "\nGICR_TYPER=");
    p = append_hex64(r->text, cap, p, r->gicr_typer);
    p = append_str(r->text, cap, p, "\nFBDIAG DONE\n");
}

#ifndef FBDIAG_QEMU_PL011
static void toprgu_fallback_reset(void)
{
    volatile uint32_t *mode  = (volatile uint32_t *)(MT6897_TOPRGU_BASE + TOPRGU_WDT_MODE);
    volatile uint32_t *swrst = (volatile uint32_t *)(MT6897_TOPRGU_BASE + TOPRGU_WDT_SWRST);

    *mode = TOPRGU_MODE_KEY | 0x007dU;
    __asm__ volatile("dsb sy; isb");
    *swrst = TOPRGU_SWRST_KEY;
    __asm__ volatile("dsb sy; isb");
}
#endif

void fbdiag_main(uint64_t fdt_ptr)
{
    g_report.magic = 0x46424447U; /* "FBDG" */
    g_report.version = 2U;
    g_report.current_el = read_current_el();
    g_report.sctlr = read_sctlr_for_el(g_report.current_el);
    g_report.mpidr = read_mpidr();
    g_report.midr = read_midr();
    g_report.cntfrq = read_cntfrq();
    g_report.fdt_ptr = fdt_ptr;

    if (fdt_ptr != 0 && (fdt_ptr & 0x3ULL) == 0) {
        (void)fdt_mini_parse((const void *)(uintptr_t)fdt_ptr, &g_report.fdt);
    }

#ifdef FBDIAG_QEMU_PL011
    /* Exercise real GICv3 driver against QEMU virt emulated GICv3 */
    struct mt6897_gicv3_info ginfo;
    if (mt6897_gicd_init(QEMU_VIRT_GICD_BASE, 10000U, &ginfo) == 0 &&
        mt6897_gicr_wake_cpu(QEMU_VIRT_GICR_BASE, 0U, 10000U) == 0) {
        g_report.qemu_gic_ok = 1U;
        g_report.qemu_gic_irqs = ginfo.max_irqs;
    }

    /* Exercise real ARMv8 Generic Timer (20 ms delay measured via cntpct_el0) */
    uint64_t t0 = mt6897_timer_ticks();
    mt6897_delay_us(20000ULL);
    uint64_t t1 = mt6897_timer_ticks();
    g_report.qemu_timer_us = mt6897_timer_ticks_to_us(t1 - t0, g_report.cntfrq);
#endif

#ifdef FBDIAG_PROBE_GICR
    g_report.gicr_probed = 1U;
    g_report.gicr_typer = *(const volatile uint64_t *)(MT6897_GICR_BASE + MT6897_GICR_TYPER_OFF);
#else
    g_report.gicr_probed = 0U;
    g_report.gicr_typer = 0ULL;
#endif

    /* Probe DISP_OVL0 (0x14402000) for active LK framebuffer if FDT has none */
#ifndef FBDIAG_QEMU_PL011
    if (!g_report.fdt.fb.found) {
        uint64_t ovl_pa = mt6897_ovl_read_fb_addr(&mt6897_ovl0_default_layout);
        uint32_t ow = CYBERT_PANEL_WIDTH, oh = CYBERT_PANEL_HEIGHT;
        (void)mt6897_ovl_read_l0_size(&mt6897_ovl0_default_layout, &ow, &oh);
        if (ovl_pa >= 0x40000000ULL && ovl_pa < 0x340000000ULL) {
            g_report.ovl_fb_pa = ovl_pa;
            g_report.ovl_w = ow;
            g_report.ovl_h = oh;
        }
    }
#endif

    format_report(&g_report);

    /* Mirror report to FDT-discovered pstore/ramoops, or confirmed live PA on cybert */
    uint64_t log_pa = 0ULL;
    uint64_t log_sz = 0ULL;
    if (g_report.fdt.pstore.found && g_report.fdt.pstore.size >= sizeof(g_report.text)) {
        log_pa = g_report.fdt.pstore.base;
        log_sz = g_report.fdt.pstore.size;
    }
#ifndef FBDIAG_QEMU_PL011
    else {
        log_pa = CYBERT_LIVE_RAMOOPS_PA;
        log_sz = CYBERT_LIVE_RAMOOPS_SZ;
    }
#endif
    if (log_pa != 0ULL && log_sz >= sizeof(g_report.text)) {
        char *dst = (char *)(uintptr_t)log_pa;
        for (size_t i = 0; i < sizeof(g_report.text); i++)
            dst[i] = g_report.text[i];
        clean_dcache_range(dst, sizeof(g_report.text));
    }

    /* Render report to FDT-discovered or DISP_OVL0-discovered framebuffer */
    uint64_t draw_pa = 0ULL;
    uint32_t draw_w = 0U, draw_h = 0U, draw_stride = 0U;
    if (g_report.fdt.fb.found && g_report.fdt.fb.base != 0) {
        draw_pa = g_report.fdt.fb.base;
        draw_w = g_report.fdt.fb.width;
        draw_h = g_report.fdt.fb.height;
        draw_stride = g_report.fdt.fb.stride;
    } else if (g_report.ovl_fb_pa != 0ULL) {
        draw_pa = g_report.ovl_fb_pa;
        draw_w = g_report.ovl_w;
        draw_h = g_report.ovl_h;
        draw_stride = draw_w * 4U;
    }
    if (draw_pa != 0ULL && draw_w > 0U && draw_h > 0U) {
        struct fb_console fb;
        uint32_t scale = (draw_w >= 1000U) ? 3U : 2U;
        if (fb_console_init(&fb, (void *)(uintptr_t)draw_pa,
                            draw_w, draw_h, draw_stride, scale) == 0) {
            fb_console_clear(&fb);
            fb_console_puts(&fb, g_report.text);
            clean_dcache_range((void *)(uintptr_t)draw_pa,
                               (size_t)draw_stride * draw_h);
        }
    }

#ifndef FBDIAG_QEMU_PL011
    /* Hold 20 seconds on real hardware so the owner can read the screen clearly */
    mt6897_delay_us(20000000ULL);
#endif

#ifdef FBDIAG_QEMU_PL011
    /* Render to emulated 640x360 framebuffer and save via ARM64 semihosting */
    struct fb_console qfb;
    if (fb_console_init(&qfb, g_qemu_fb, QEMU_FB_W, QEMU_FB_H, QEMU_FB_W * 4U, 2U) == 0) {
        fb_console_clear(&qfb);
        fb_console_puts(&qfb, g_report.text);
        qemu_dump_fb_semihost("/tmp/fbdiag-screen.raw", g_qemu_fb, sizeof(g_qemu_fb));
    }

    qemu_uart_puts(g_report.text);
    (void)psci_call(PSCI_SYSTEM_OFF, 0, 0, 0);
#else
    /* Auto-return to Android: PSCI SYSTEM_RESET first, TOPRGU as fallback */
    (void)psci_call(PSCI_SYSTEM_RESET, 0, 0, 0);
    toprgu_fallback_reset();
#endif
}
