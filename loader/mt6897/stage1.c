/*
 * stage1.c — MT6897 stage-1 chainloader for cybert (Motorola Edge 60 Pro).
 *
 * Responsibilities:
 *   1. On device builds, arm MT6897 TOPRGU auto-return watchdog (30 s).
 *   2. Parse the live FDT in x0 via fdt_mini_parse() and populate the
 *      binary struct cybert_handoff ("CYB1") record.
 *   3. In QEMU CI (-DSTAGE1_QEMU_PL011=1 with -smp 4), exercise real
 *      ARM PSCI 1.0 CPU_ON to bring up secondary Cortex-A76 cores 1..3.
 *   4. Validate any attached UEFI FD (_FVH signature at offset 40) before
 *      jumping; otherwise cleanly return via PSCI.
 *
 * Off-device build & 4-core QEMU AArch64 virt SMP verified; NOT YET RUN ON PHONE.
 */

#include <stdint.h>
#include <stddef.h>
#include "handoff.h"
#include "../../payload/fbdiag/fdt_mini.h"
#include "../../payload/fbdiag/fb_console.h"
#include "../../drivers/mt6897_toprgu.h"
#include "../../drivers/mt6897_psci.h"
#include "../../drivers/mt6897_timer.h"
#ifdef STAGE1_EMBEDDED_EFI
#include "pe_loader.h"
#include "uefi_shim.h"
#ifdef STAGE1_QEMU_PL011
#include "qemu_ramfb.h"
#endif
extern const uint8_t embedded_efi_start[];
extern const uint8_t embedded_efi_end[];
#endif
#ifdef STAGE1_EMBEDDED_PAYLOAD
extern const uint8_t embedded_payload_start[];
extern const uint8_t embedded_payload_end[];
#define STAGE1_XNUP_PAYLOAD_PA 0xF0000000ULL
#endif

/* Confirmed MT6897 MMIO addresses (boards/cybert/soc.dtsi) */
#define MT6897_GICD_TYPER_PA  0x0c400004ULL
#define MT6897_GICR_TYPER_PA  0x0c440008ULL
#define MT6897_UFSHCI_CAP_PA  0x112b0000ULL
#define MT6897_UFSHCI_VER_PA  0x112b0008ULL

/* EFI_FIRMWARE_VOLUME_HEADER signature "_FVH" at byte offset 40 */
#define EFI_FVH_SIGNATURE_OFF 40u
#define EFI_FVH_SIGNATURE_LE  0x4856465fu /* "_FVH" little-endian */

#ifdef STAGE1_QEMU_PL011
#define QEMU_PL011_BASE 0x09000000ULL
#define PL011_DR        0x000ULL
#define PL011_FR        0x018ULL
#define PL011_FR_TXFF   (1u << 5)
#define STAGE1_CONDUIT  MT6897_PSCI_HVC
#else
#define STAGE1_CONDUIT  MT6897_PSCI_SMC
#endif

extern void stage1_secondary_entry(void);
extern void stage1_jump_uefi(uint64_t entry_pa, uint64_t handoff_pa);
#ifdef STAGE1_QEMU_PL011
extern const uint8_t qemu_stage2_fvh[];
extern const uint8_t qemu_stage2_fvh_end[];
#endif

/* Written by secondary cores in start.S via stlr */
volatile uint32_t g_secondary_online[8];
static struct cybert_handoff g_handoff;

static inline uint64_t read_current_el(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(v));
    return (v >> 2) & 0x3ULL;
}

static int uefi_fd_valid(const void *fd, size_t size)
{
    if (!fd || size < 64u)
        return 0;
    const uint8_t *b = (const uint8_t *)fd;
    uint32_t sig = (uint32_t)b[EFI_FVH_SIGNATURE_OFF + 0] |
                   ((uint32_t)b[EFI_FVH_SIGNATURE_OFF + 1] << 8) |
                   ((uint32_t)b[EFI_FVH_SIGNATURE_OFF + 2] << 16) |
                   ((uint32_t)b[EFI_FVH_SIGNATURE_OFF + 3] << 24);
    return sig == EFI_FVH_SIGNATURE_LE;
}

#ifdef STAGE1_QEMU_PL011
static void uart_puts(const char *s)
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

static void uart_put_hex64(uint64_t v)
{
    static const char hex[] = "0123456789abcdef";
    char buf[19];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++)
        buf[2 + i] = hex[(v >> (60 - i * 4)) & 0xfu];
    buf[18] = '\0';
    uart_puts(buf);
}

#ifndef STAGE1_EMBEDDED_EFI
static uint32_t qemu_smp_bringup_4cores(void)
{
    uint32_t online = 1u; /* CPU 0 already online */
    uint64_t entry = (uint64_t)(uintptr_t)&stage1_secondary_entry;

    for (uint32_t cpu = 1u; cpu < 4u; cpu++) {
        /* QEMU virt MPIDRs for -smp 4 are 0, 1, 2, 3 */
        if (mt6897_psci_cpu_on(MT6897_PSCI_HVC, (uint64_t)cpu, entry, (uint64_t)cpu) == PSCI_RET_SUCCESS) {
            for (unsigned spin = 0; spin < 2000000u; spin++) {
                if (g_secondary_online[cpu] != 0u) {
                    online++;
                    break;
                }
                __asm__ volatile("yield" ::: "memory");
            }
        }
    }
    return online;
}

#endif

void qemu_stage2_c_entry(const struct cybert_handoff *h)
{
    if (h && h->magic == CYBERT_HANDOFF_MAGIC && h->dram_base == CYBERT_KERNEL_LOAD_PA) {
        uart_puts("STAGE2_UEFI_HANDOFF_OK MAGIC=");
        uart_put_hex64(h->magic);
        uart_puts("\n");
    } else {
        uart_puts("STAGE2_UEFI_HANDOFF_FAIL\n");
    }
    mt6897_psci_system_off(MT6897_PSCI_HVC);
    for (;;)
        __asm__ volatile("wfi");
}
#else
static void fb_put_hex64(struct fb_console *fb, uint64_t v)
{
    static const char hex[] = "0123456789abcdef";
    char buf[19];
    buf[0] = '0';
    buf[1] = 'x';
    for (int i = 0; i < 16; i++)
        buf[2 + i] = hex[(v >> (60 - i * 4)) & 0xfu];
    buf[18] = '\0';
    fb_console_puts(fb, buf);
}

void stage1_report_exception(uint64_t esr, uint64_t elr, uint64_t far)
{
    if (g_handoff.fb.phys_base != 0ULL) {
        struct fb_console efb;
        if (fb_console_init(&efb, (void *)(uintptr_t)g_handoff.fb.phys_base,
                            g_handoff.fb.width, g_handoff.fb.height,
                            g_handoff.fb.stride_bytes, 3U) == 0) {
            efb.fg_color = 0xffffff00U; /* bright yellow on red banner */
            efb.bg_color = 0xff600000U;
            fb_console_fill_rect(&efb, 0U, 1950U, efb.width, 320U, efb.bg_color);
            efb.cursor_x = 64U;
            efb.cursor_y = 1980U;
            fb_console_puts(&efb, "STAGE1 EXCEPTION\nESR=");
            fb_put_hex64(&efb, esr);
            fb_console_puts(&efb, "\nELR=");
            fb_put_hex64(&efb, elr);
            fb_console_puts(&efb, "\nFAR=");
            fb_put_hex64(&efb, far);
            fb_console_puts(&efb, "\n");
            __asm__ volatile("dsb sy" ::: "memory");
        }
    }
    mt6897_delay_us(45000000ULL);
}

static uint32_t mt6897_smp_probe_8cores(void)
{
    uint32_t online = 1u; /* CPU 0 already online */
    uint64_t entry = (uint64_t)(uintptr_t)&stage1_secondary_entry;

    for (uint32_t cpu = 1u; cpu < MT6897_NUM_CORES; cpu++) {
        uint64_t mpidr = mt6897_core_mpidr(cpu);
        if (mt6897_psci_cpu_on(MT6897_PSCI_SMC, mpidr, entry, (uint64_t)cpu) == PSCI_RET_SUCCESS) {
            for (unsigned spin = 0; spin < 2000000u; spin++) {
                if (g_secondary_online[cpu] != 0u) {
                    online++;
                    break;
                }
                __asm__ volatile("yield" ::: "memory");
            }
        }
    }
    return online;
}
#endif

void stage1_main(uint64_t fdt_ptr)
{
#ifndef STAGE1_QEMU_PL011
    /* Arm hard 30-second auto-return watchdog on real MT6897 hardware */
    (void)mt6897_toprgu_arm(MT6897_TOPRGU_BASE, 30u);
#endif

    struct fdt_summary fdt;
    int fdt_ok = (fdt_ptr != 0 && (fdt_ptr & 0x3ULL) == 0 &&
                  fdt_mini_parse((const void *)(uintptr_t)fdt_ptr, &fdt) == 0);

    g_handoff.magic = CYBERT_HANDOFF_MAGIC;
    g_handoff.version = CYBERT_HANDOFF_VERSION;
    g_handoff.entry_el = (uint32_t)read_current_el();
    g_handoff.flags = fdt_ok ? 1u : 0u;
    g_handoff.fdt_pa = fdt_ptr;
    g_handoff.fdt_size = fdt_ok ? fdt.totalsize : 0u;
    g_handoff.dram_base = (fdt_ok && fdt.memory.found) ? fdt.memory.base : 0ULL;
    g_handoff.dram_size = (fdt_ok && fdt.memory.found) ? fdt.memory.size : 0ULL;
    g_handoff.pstore_pa = (fdt_ok && fdt.pstore.found) ? fdt.pstore.base : 0ULL;
    g_handoff.pstore_size = (fdt_ok && fdt.pstore.found) ? fdt.pstore.size : 0ULL;
    g_handoff.uefi_fd_pa = 0ULL;
    g_handoff.uefi_fd_size = 0ULL;

    if (fdt_ok && fdt.fb.found) {
        g_handoff.fb.phys_base = fdt.fb.base;
        g_handoff.fb.size = fdt.fb.size;
        g_handoff.fb.width = fdt.fb.width;
        g_handoff.fb.height = fdt.fb.height;
        g_handoff.fb.stride_bytes = fdt.fb.stride;
        g_handoff.fb.pixel_format = 1u;
    }

#ifdef STAGE1_QEMU_PL011
    uint32_t psci_ver = mt6897_psci_version(MT6897_PSCI_HVC);
#ifdef STAGE1_EMBEDDED_EFI
    if (fdt_ok && fdt_can_stage(&fdt, 0x4c000000ULL, 0x800000ULL) &&
        qemu_ramfb_init(&g_handoff.fb) == 0)
        uart_puts("STAGE1 RAMFB READY\n");
    /* Leave secondary CPUs powered off for XNU's PSCI CPU_ON calls. */
    uint32_t smp_online = 1u;
#else
    uint32_t smp_online = qemu_smp_bringup_4cores();
#endif

    uart_puts("HakiOS cybert stage1 v2\n");
    uart_puts("HANDOFF MAGIC=");
    uart_put_hex64(g_handoff.magic);
    uart_puts(" EL=");
    uart_put_hex64(g_handoff.entry_el);
    uart_puts("\nPSCI_VER=");
    uart_put_hex64(psci_ver);
    uart_puts(" SMP_ONLINE_CPUS=");
    uart_put_hex64(smp_online);
    uart_puts("\nFDT_PA=");
    uart_put_hex64(g_handoff.fdt_pa);
    uart_puts(" DRAM_BASE=");
    uart_put_hex64(g_handoff.dram_base);
    uart_puts(" DRAM_SIZE=");
    uart_put_hex64(g_handoff.dram_size);
    uart_puts("\nSTAGE1 HANDOFF READY\n");

    /* Attach embedded _FVH stage-2 stub to prove stage1_jump_uefi() in QEMU CI */
    g_handoff.uefi_fd_pa = (uint64_t)(uintptr_t)qemu_stage2_fvh;
    g_handoff.uefi_fd_size = (uint64_t)(uintptr_t)(qemu_stage2_fvh_end - qemu_stage2_fvh);
#else
    /* Real Edge 60 Pro (MT6897) Phase 3A/3B hardware bring-up on live framebuffer */
    struct fb_console fb;
    int have_fb = 0;
#ifdef STAGE1_EMBEDDED_EFI
    uint32_t fb_scale = 2U; /* fits full 52-col HakiOS XNULOADER v3 banner cleanly */
#else
    uint32_t fb_scale = 4U;
#endif
    if (g_handoff.fb.phys_base != 0ULL &&
        fb_console_init(&fb, (void *)(uintptr_t)g_handoff.fb.phys_base,
                        g_handoff.fb.width, g_handoff.fb.height,
                        g_handoff.fb.stride_bytes, fb_scale) == 0) {
        have_fb = 1;
        fb_console_fill_rect(&fb, 0U, 140U, fb.width, 1800U, fb.bg_color);
        fb_console_fill_rect(&fb, fb.margin_x, 165U,
                             fb.width - 2U * fb.margin_x, 12U, fb.fg_color);
        fb_console_puts(&fb, "HAKIOS CYBERT STAGE1 V3\n");
    }

    uint32_t psci_ver = mt6897_psci_version(MT6897_PSCI_SMC);
    if (have_fb) {
        fb_console_puts(&fb, "PSCI_VER=");
        fb_put_hex64(&fb, psci_ver);
        fb_console_puts(&fb, "\n");
        __asm__ volatile("dsb sy" ::: "memory");
    }

    uint32_t smp_online = mt6897_smp_probe_8cores();
    if (have_fb) {
        fb_console_puts(&fb, "SMP_ONLINE=");
        fb_put_hex64(&fb, smp_online);
        fb_console_puts(&fb, " / 8\n");
        __asm__ volatile("dsb sy" ::: "memory");
    }

    if (have_fb) {
        fb_console_puts(&fb, "GICD_TYPER=");
        __asm__ volatile("dsb sy" ::: "memory");
        uint32_t gicd_typer = *(const volatile uint32_t *)(uintptr_t)MT6897_GICD_TYPER_PA;
        fb_put_hex64(&fb, gicd_typer);
        fb_console_puts(&fb, "\nGICR_TYPER=");
        __asm__ volatile("dsb sy" ::: "memory");
        uint64_t gicr_typer = *(const volatile uint64_t *)(uintptr_t)MT6897_GICR_TYPER_PA;
        fb_put_hex64(&fb, gicr_typer);
        fb_console_puts(&fb, "\nUFS_VER=");
        __asm__ volatile("dsb sy" ::: "memory");
        uint32_t ufs_ver = *(const volatile uint32_t *)(uintptr_t)MT6897_UFSHCI_VER_PA;
        fb_put_hex64(&fb, ufs_ver);
        fb_console_puts(&fb, "\nUFS_CAP=");
        __asm__ volatile("dsb sy" ::: "memory");
        uint32_t ufs_cap = *(const volatile uint32_t *)(uintptr_t)MT6897_UFSHCI_CAP_PA;
        fb_put_hex64(&fb, ufs_cap);
        fb_console_puts(&fb, "\nCYB1 HANDOFF READY\n");
        __asm__ volatile("dsb sy" ::: "memory");
    }
#endif

#ifdef STAGE1_EMBEDDED_EFI
    /* PE image must fit between the load address and the allocator. */
    if (!fdt_ok || !fdt_can_stage(&fdt, 0x50000000ULL, 0x02000000ULL))
        return;
#endif
#ifdef STAGE1_EMBEDDED_PAYLOAD
    /* Copy embedded XNUP payload (kernel + boot-args) to 0xF0000000 before entering UEFI */
    {
        size_t plen = (size_t)(embedded_payload_end - embedded_payload_start);
        if (!fdt_ok || plen > 0x4000000ULL ||
            !fdt_can_stage(&fdt, STAGE1_XNUP_PAYLOAD_PA, plen))
            return;
        uint64_t *dst64 = (uint64_t *)(uintptr_t)STAGE1_XNUP_PAYLOAD_PA;
        const uint64_t *src64 = (const uint64_t *)embedded_payload_start;
        size_t words = plen / 8u;
        for (size_t i = 0; i < words; i++) {
            dst64[i] = src64[i];
#ifndef STAGE1_QEMU_PL011
            if ((i & 0x1ffffu) == 0u)
                mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
#endif
        }
        uint8_t *dst8 = (uint8_t *)(uintptr_t)(STAGE1_XNUP_PAYLOAD_PA + words * 8u);
        const uint8_t *src8 = embedded_payload_start + words * 8u;
        for (size_t i = words * 8u; i < plen; i++)
            dst8[i - words * 8u] = src8[i - words * 8u];
        __asm__ volatile("dsb sy; isb" ::: "memory");
    }
#endif

#ifdef STAGE1_EMBEDDED_EFI
    /* Load and execute embedded PE32+ UEFI application (e.g. HakiOS XNULOADER v3) */
    {
        size_t efi_len = (size_t)(embedded_efi_end - embedded_efi_start);
        struct pe_loaded_image loaded;
        uint64_t load_pa = 0x50000000ULL;
        if (pe_load_aarch64(embedded_efi_start, efi_len, load_pa, &loaded) == 0) {
            struct cybert_uefi_cfg ucfg;
            ucfg.handoff = &g_handoff;
            ucfg.reserved = &fdt.reserved;
#ifdef STAGE1_QEMU_PL011
            ucfg.fb = NULL;
            ucfg.uart_puts = uart_puts;
            ucfg.alloc_base = 0x52000000ULL;
            ucfg.alloc_limit = 0x5e000000ULL;
            ucfg.max_stall_us = 500000ULL; /* 0.5 s hold in QEMU CI */
            ucfg.use_hvc_psci = 1;
#else
            ucfg.fb = have_fb ? &fb : NULL;
            ucfg.uart_puts = NULL;
            ucfg.alloc_base = 0x52000000ULL;
            ucfg.alloc_limit = 0x90000000ULL;
            ucfg.max_stall_us = 25000000ULL; /* 25 s hold on phone then auto-return */
            ucfg.use_hvc_psci = 0;
#ifdef STAGE1_EMBEDDED_PAYLOAD
            /* XNULOADER scans ~44 MB of uncached DRAM before jumping to XNU;
             * disable the 30 s TOPRGU watchdog so it doesn't cut off kernel load. */
            mt6897_toprgu_disable(MT6897_TOPRGU_BASE);
#else
            mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
#endif
#endif
            (void)cybert_uefi_run_efi(&ucfg, loaded.image_base, loaded.entry_point);
        }
    }
#endif

    if (g_handoff.uefi_fd_pa != 0ULL &&
        uefi_fd_valid((const void *)(uintptr_t)g_handoff.uefi_fd_pa,
                      (size_t)g_handoff.uefi_fd_size)) {
        stage1_jump_uefi(g_handoff.uefi_fd_pa, (uint64_t)(uintptr_t)&g_handoff);
    }

#ifdef STAGE1_QEMU_PL011
    mt6897_psci_system_off(STAGE1_CONDUIT);
#else
    /* Hold 45 seconds (kicking TOPRGU every 2 s) so owner can read all values comfortably */
    for (int sec2 = 0; sec2 < 22; sec2++) {
        mt6897_toprgu_kick(MT6897_TOPRGU_BASE);
        mt6897_delay_us(2000000ULL);
    }
    mt6897_psci_system_reset(STAGE1_CONDUIT);
    mt6897_toprgu_swrst(MT6897_TOPRGU_BASE);
#endif
}
