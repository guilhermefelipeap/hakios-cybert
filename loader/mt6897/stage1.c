/*
 * stage1.c — MT6897 stage-1 chainloader for cybert (Motorola Edge 60 Pro).
 *
 * Responsibilities:
 *   1. On device builds, arm MT6897 TOPRGU auto-return watchdog (30 s) so
 *      any downstream hang always returns cleanly to Android.
 *   2. Parse the live FDT in x0 via fdt_mini_parse() and populate the
 *      binary struct cybert_handoff ("CYB1") record.
 *   3. Validate any attached UEFI FD (_FVH signature at offset 40) before
 *      jumping; when no UEFI FD is attached yet, report the handoff summary
 *      and exit cleanly via PSCI.
 *
 * Off-device build & QEMU AArch64 virt verified; NOT YET RUN ON THE PHONE.
 */

#include <stdint.h>
#include <stddef.h>
#include "handoff.h"
#include "../../payload/fbdiag/fdt_mini.h"
#include "../../drivers/mt6897_toprgu.h"

#define PSCI_SYSTEM_OFF   0x84000008ULL
#define PSCI_SYSTEM_RESET 0x84000009ULL

/* EFI_FIRMWARE_VOLUME_HEADER signature "_FVH" at byte offset 40 */
#define EFI_FVH_SIGNATURE_OFF 40u
#define EFI_FVH_SIGNATURE_LE  0x4856465fu /* "_FVH" little-endian */

#ifdef STAGE1_QEMU_PL011
#define QEMU_PL011_BASE 0x09000000ULL
#define PL011_DR        0x000ULL
#define PL011_FR        0x018ULL
#define PL011_FR_TXFF   (1u << 5)
#endif

extern uint64_t stage1_psci_call(uint64_t fid, uint64_t a1, uint64_t a2, uint64_t a3);
extern void     stage1_jump_uefi(uint64_t entry_pa, uint64_t handoff_pa);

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
        g_handoff.fb.pixel_format = 1u; /* XRGB8888 */
    }

#ifdef STAGE1_QEMU_PL011
    uart_puts("HakiOS cybert stage1 v1\n");
    uart_puts("HANDOFF MAGIC=");
    uart_put_hex64(g_handoff.magic);
    uart_puts(" EL=");
    uart_put_hex64(g_handoff.entry_el);
    uart_puts("\nFDT_PA=");
    uart_put_hex64(g_handoff.fdt_pa);
    uart_puts(" DRAM_BASE=");
    uart_put_hex64(g_handoff.dram_base);
    uart_puts(" DRAM_SIZE=");
    uart_put_hex64(g_handoff.dram_size);
    uart_puts("\nUEFI_FD=NONE (expected until Mu-Silicium MT6897 FD lands)\n");
    uart_puts("STAGE1 HANDOFF READY\n");
#endif

    /* Jump only if a valid UEFI FD is attached and verified */
    if (g_handoff.uefi_fd_pa != 0ULL &&
        uefi_fd_valid((const void *)(uintptr_t)g_handoff.uefi_fd_pa,
                      (size_t)g_handoff.uefi_fd_size)) {
        stage1_jump_uefi(g_handoff.uefi_fd_pa, (uint64_t)(uintptr_t)&g_handoff);
    }

#ifdef STAGE1_QEMU_PL011
    (void)stage1_psci_call(PSCI_SYSTEM_OFF, 0, 0, 0);
#else
    (void)stage1_psci_call(PSCI_SYSTEM_RESET, 0, 0, 0);
    mt6897_toprgu_swrst(MT6897_TOPRGU_BASE);
#endif
}
