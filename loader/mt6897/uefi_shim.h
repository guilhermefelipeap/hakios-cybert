/*
 * uefi_shim.h — Minimal freestanding UEFI 2.x Boot/Runtime Services shim
 * for running HakiOS XNULOADER v3 (loader.efi) directly from MT6897 stage1.
 */
#ifndef CYBERT_UEFI_SHIM_H
#define CYBERT_UEFI_SHIM_H

#include <stdint.h>
#include "handoff.h"
#include "../../payload/fbdiag/fdt_mini.h"
#include "../../payload/fbdiag/fb_console.h"

typedef void (*cybert_puts_fn)(const char *s);

struct cybert_uefi_cfg {
    const struct cybert_handoff *handoff;
    const struct fdt_reservations *reserved;
    struct fb_console           *fb;        /* optional framebuffer console */
    cybert_puts_fn               uart_puts; /* optional UART echo (QEMU) */
    uint64_t                     alloc_base;
    uint64_t                     alloc_limit;
    uint64_t                     max_stall_us; /* auto-reset guard if loader holds */
    int                          use_hvc_psci; /* 1 for QEMU HVC, 0 for MT6897 SMC */
};

/*
 * Initialize the static UEFI tables (SystemTable, BootServices, RuntimeServices,
 * GOP, ConOut, FDT config table) and jump into a loaded PE32+ efi_main().
 */
int cybert_uefi_run_efi(const struct cybert_uefi_cfg *cfg,
                        uint64_t image_base, uint64_t entry_point);

#endif /* CYBERT_UEFI_SHIM_H */
