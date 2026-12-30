/*
 * ARM64 Linux Image entry for cybert (MT6897) stage-1 chainloader.
 * Standard 64-byte ARM64 header ("ARMd", text_offset = 0, flags = 0xa).
 */

    .section .text.boot, "ax"
    .global _image_start
    .global _start
    .global stage1_psci_call
    .global stage1_jump_uefi

_image_start:
    b       _start
    .word   0
    .quad   0
    .quad   _image_end - _image_start
    .quad   0x000000000000000a
    .quad   0
    .quad   0
    .quad   0
    .ascii  "ARM\x64"
    .word   0

_start:
    msr     daifset, #0xf
    mov     x19, x0                     /* preserve FDT pointer from LK / QEMU */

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
    adrp    x1, __stack_top
    add     x1, x1, :lo12:__stack_top
    mov     sp, x1

    mov     x0, x19
    bl      stage1_main

    /* Fallback reset/poweroff */
    ldr     x0, =0x84000009
    mov     x1, xzr
    mov     x2, xzr
    mov     x3, xzr
#ifdef STAGE1_QEMU_PL011
    hvc     #0
#else
    smc     #0
#endif

3:
    wfi
    b       3b

/* uint64_t stage1_psci_call(uint64_t fid, uint64_t a1, uint64_t a2, uint64_t a3) */
stage1_psci_call:
#ifdef STAGE1_QEMU_PL011
    hvc     #0
#else
    smc     #0
#endif
    ret

/* void stage1_jump_uefi(uint64_t entry_pa, uint64_t handoff_pa) */
stage1_jump_uefi:
    mov     x2, x0
    mov     x0, x1                      /* x0 = &cybert_handoff */
    mov     x1, xzr
    dsb     sy
    isb
    br      x2
