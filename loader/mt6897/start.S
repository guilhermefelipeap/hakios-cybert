/*
 * ARM64 Linux Image entry for cybert (MT6897) stage-1 chainloader.
 * Standard 64-byte ARM64 header ("ARMd", text_offset = 0, flags = 0xa).
 * Includes secondary-core SMP trampoline for PSCI CPU_ON verification.
 */

    .section .text.boot, "ax"
    .global _image_start
    .global _start
    .global stage1_secondary_entry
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

    /* Self-relocate R_AARCH64_RELATIVE (type 1027) entries for GKI LK load slide */
    adr     x20, _image_start
    adrp    x1, __rela_start
    add     x1, x1, :lo12:__rela_start
    adrp    x2, __rela_end
    add     x2, x2, :lo12:__rela_end
    mov     w5, #1027
reloc_loop:
    cmp     x1, x2
    b.hs    reloc_done
    ldp     x3, x4, [x1]
    ldr     x6, [x1, #16]
    add     x1, x1, #24
    cmp     w4, w5
    b.ne    reloc_loop
    add     x6, x6, x20
    str     x6, [x20, x3]
    b       reloc_loop
reloc_done:
    dsb     sy
    isb

    /* Install fail-safe VBAR_EL1/EL2 exception vectors */
    adrp    x1, stage1_vectors
    add     x1, x1, :lo12:stage1_vectors
    mrs     x2, CurrentEL
    lsr     x2, x2, #2
    cmp     x2, #2
    b.eq    0f
    msr     vbar_el1, x1
    /* Enable L1 instruction cache (SCTLR_EL1.I, bit 12) for fast memcpy loops */
    ic      iallu
    dsb     sy
    isb
    mrs     x3, sctlr_el1
    orr     x3, x3, #(1 << 12)
    msr     sctlr_el1, x3
    /* Enable FP/SIMD at EL1/EL0 (CPACR_EL1.FPEN = 0b11) — required by XNU */
    mov     x3, #(3 << 20)
    msr     cpacr_el1, x3
    b       10f
0:
    msr     vbar_el2, x1
10:
    isb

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

    /* Fallback reset */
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

/*
 * Secondary CPU entry from PSCI CPU_ON:
 *   x0 = context_id (1-based cpu index, 1..7)
 * Marks g_secondary_online[x0] = 1 with release barrier, then PSCI CPU_OFF.
 */
stage1_secondary_entry:
    msr     daifset, #0xf
    adrp    x1, g_secondary_online
    add     x1, x1, :lo12:g_secondary_online
    mov     w2, #1
    add     x1, x1, x0, lsl #2
    stlr    w2, [x1]
    dsb     sy

    /* Return secondary core cleanly via PSCI CPU_OFF (0x84000002) */
    ldr     x0, =0x84000002
    mov     x1, xzr
    mov     x2, xzr
    mov     x3, xzr
#ifdef STAGE1_QEMU_PL011
    hvc     #0
#else
    smc     #0
#endif
4:
    wfi
    b       4b

/* void stage1_jump_uefi(uint64_t entry_pa, uint64_t handoff_pa) */
stage1_jump_uefi:
    mov     x2, x0
    mov     x0, x1                      /* x0 = &cybert_handoff */
    mov     x1, xzr
    dsb     sy
    isb
    br      x2

stage1_abort_reset:
#ifdef STAGE1_QEMU_PL011
    ldr     x0, =0x84000008
    mov     x1, xzr
    mov     x2, xzr
    mov     x3, xzr
    hvc     #0
#else
    mrs     x0, esr_el1
    mrs     x1, elr_el1
    mrs     x2, far_el1
    adrp    x3, __stack_top
    add     x3, x3, :lo12:__stack_top
    mov     sp, x3
    bl      stage1_report_exception
    ldr     x0, =0x84000009
    mov     x1, xzr
    mov     x2, xzr
    mov     x3, xzr
    smc     #0
#endif
9:
    wfi
    b       9b

    .balign 2048
stage1_vectors:
    .rept 16
    b       stage1_abort_reset
    .space  124, 0
    .endr
