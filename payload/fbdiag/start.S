/*
 * ARM64 Linux Image entry for cybert (MT6897) diagnostic payload.
 * Matches stock boot.img v4 decompressed kernel header:
 *   text_offset = 0x0, flags = 0xa (4K pages, LE, load anywhere), magic = "ARMd".
 */

    .section .text.boot, "ax"
    .global _image_start
    .global _start
    .global psci_call

_image_start:
    /* 64-byte ARM64 Linux Image header */
    b       _start                      /* code0: branch to entry */
    .word   0                           /* code1 */
    .quad   0                           /* text_offset = 0x0 */
    .quad   _image_end - _image_start   /* image_size */
    .quad   0x000000000000000a          /* flags: LE, 4KB pages, anywhere */
    .quad   0                           /* res2 */
    .quad   0                           /* res3 */
    .quad   0                           /* res4 */
    .ascii  "ARM\x64"                   /* magic = "ARMd" */
    .word   0                           /* res5 */

_start:
    /* Mask Debug, SError, IRQ, FIQ */
    msr     daifset, #0xf

    /* Preserve FDT pointer passed by LK / QEMU in x0 */
    mov     x19, x0

    /* Zero .bss */
    adrp    x1, __bss_start
    add     x1, x1, :lo12:__bss_start
    adrp    x2, __bss_end
    add     x2, x2, :lo12:__bss_end
1:
    cmp     x1, x2
    b.hs    2f
    str     xzr, [x1], #8
    b       1b
2:
    /* Set up 64 KiB stack */
    adrp    x1, __stack_top
    add     x1, x1, :lo12:__stack_top
    mov     sp, x1

    /* Enter C diagnostic routine: fbdiag_main(uint64_t fdt_ptr) */
    mov     x0, x19
    bl      fbdiag_main

    /* Fallback: PSCI SYSTEM_RESET (0x84000009) */
    ldr     x0, =0x84000009
    mov     x1, xzr
    mov     x2, xzr
    mov     x3, xzr
#ifdef FBDIAG_QEMU_PL011
    hvc     #0
#else
    smc     #0
#endif

3:
    wfi
    b       3b

/* uint64_t psci_call(uint64_t fid, uint64_t a1, uint64_t a2, uint64_t a3) */
psci_call:
#ifdef FBDIAG_QEMU_PL011
    hvc     #0
#else
    smc     #0
#endif
    ret
