/* Read-only CPU identification guest for QEMU virt. No OS, storage or network. */
    .section .text, "ax"
    .global _image_start
_image_start:
    b       boot
    .word   0
    .quad   0
    .quad   image_end - _image_start
    .quad   0xa
    .quad   0
    .quad   0
    .quad   0
    .ascii  "ARM\x64"
    .word   0

    .macro read_id label, register
    adr     x4, \label
    bl      puts
    mrs     x5, \register
    bl      hex64
    adr     x4, newline
    bl      puts
    .endm

boot:
    msr     daifset, #0xf
    mov     x20, #0x09000000           /* QEMU virt PL011 */
    adr     x4, begin
    bl      puts
    read_id currentel, CurrentEL
    read_id midr, MIDR_EL1
    read_id mmfr0, ID_AA64MMFR0_EL1
    read_id mmfr2, ID_AA64MMFR2_EL1
    read_id isar1, ID_AA64ISAR1_EL1
    read_id isar2, ID_AA64ISAR2_EL1
    adr     x4, done
    bl      puts

#ifdef CYBERT_STANDALONE_PAC
    /* Isolated synthetic PAC exercise: no loaded OS, no existing keys,
     * no physical device. Only authenticate values we just signed. */
    adr     x4, pac_begin
    bl      puts
    mov     x19, #0
    mrs     x0, CurrentEL
    cmp     x0, #4
    b.ne    pac_unsupported
    mrs     x0, SCTLR_EL1
    tbnz    x0, #0, pac_unsupported  /* do not change live MMU configuration */
    mrs     x1, ID_AA64ISAR1_EL1
    ubfx    x2, x1, #4, #4
    cbnz    x2, pac_advertised
    ubfx    x2, x1, #8, #4
    cbnz    x2, pac_advertised
    mrs     x1, ID_AA64ISAR2_EL1
    ubfx    x2, x1, #12, #4
    cbz     x2, pac_unsupported
pac_advertised:
    cmp     x2, #5
    b.hi    pac_unsupported
    /* 48-bit virtual address sizes, 4 KiB granules, TBI disabled.
     * With MMU off this is used only as PAC address metadata. */
    movz    x1, #0x0010
    movk    x1, #0x8010, lsl #16
    movk    x1, #2, lsl #32
    msr     TCR_EL1, x1
    /* Fixed synthetic keys for this disposable test guest only. */
    movz    x1, #0x193a
    movk    x1, #0x4f82, lsl #16
    movk    x1, #0x51bc, lsl #32
    movk    x1, #0xd706, lsl #48
    msr     APIAKeyLo_EL1, x1
    mvn     x1, x1
    msr     APIAKeyHi_EL1, x1
    orr     x0, x0, #(1 << 31)      /* SCTLR_EL1.EnIA */
    msr     SCTLR_EL1, x0
    isb
    mov     x9, #0x40000000         /* synthetic pointer; never dereferenced */
    mov     x10, #0
    mov     x11, #0                 /* at least one changed representation */
    mov     x12, #0                 /* at least two different signatures */
    mov     x13, #0                 /* first signature */
pac_loop:
    mov     x8, x9
    pacia   x8, x10
    cmp     x8, x9
    cset    x14, ne
    orr     x11, x11, x14
    cbnz    x10, pac_compare
    mov     x13, x8
pac_compare:
    cmp     x8, x13
    cset    x14, ne
    orr     x12, x12, x14
    autia   x8, x10
    cmp     x8, x9
    b.ne    pac_failed
    add     x10, x10, #1
    cmp     x10, #16
    b.lo    pac_loop
    cbz     x11, pac_failed
    cbz     x12, pac_failed
    mov     x19, #1
    adr     x4, pac_pass_text
    b       pac_report
pac_failed:
    adr     x4, pac_fail_text
    b       pac_report
pac_unsupported:
    adr     x4, pac_skip_text
pac_report:
    bl      puts
    adr     x4, pac_end
    bl      puts
#ifdef CYBERT_VA_LAYOUT
    /* Compare only synthetic DA signatures with the observed packed field.
     * Still MMU-off, no XNU, no real mappings. TTBR1 width stays 38 bits. */
    cbz     x19, layout_done
    adr     x4, layout_begin_text
    bl      puts
    mov     x1, #0x5a3c
    msr     APDAKeyLo_EL1, x1
    mvn     x1, x1
    msr     APDAKeyHi_EL1, x1
    mrs     x0, SCTLR_EL1
    orr     x0, x0, #(1 << 27)     /* EnDA */
    msr     SCTLR_EL1, x0
    isb
    mov     x24, #26               /* T0SZ=26 => 38-bit TTBR0 */
layout_config:
    mov     x1, #0x8000            /* 16 KiB TG0 */
    orr     x1, x1, x24
    movk    x1, #0x801a, lsl #16   /* TTBR1 T1SZ=26, 4 KiB TG1 */
    movk    x1, #0x22, lsl #32     /* IPS and TBI0 */
    msr     TCR_EL1, x1
    isb
    mrs     x2, TCR_EL1
    and     x3, x2, #0x3f
    cmp     x3, x24
    b.ne    layout_failed
    ubfx    x3, x2, #16, #6
    cmp     x3, #26
    b.ne    layout_failed
    ubfx    x3, x2, #14, #2
    cmp     x3, #2
    b.ne    layout_failed
    tbz     x2, #37, layout_failed
    mov     x27, #0x40000000       /* never accessed */
    mov     x10, #0
    mov     x25, #0                /* overlap observed */
    mov     x26, #0                /* signing changed at least one value */
layout_loop:
    mov     x8, x27
    pacda   x8, x10
    cmp     x8, x27
    cset    x14, ne
    orr     x26, x26, x14
    and     x28, x8, #0x7fffffffff8
    and     x14, x27, #0x7fffffffff8
    cmp     x28, x14
    cset    x14, ne
    orr     x25, x25, x14
    autda   x8, x10
    cmp     x8, x27
    b.ne    layout_failed
    add     x10, x10, #1
    cmp     x10, #32
    b.lo    layout_loop
    cbz     x26, layout_failed
    cmp     x24, #26
    b.ne    layout_43
    adr     x4, layout38_no
    adr     x5, layout38_yes
    cmp     x25, #0
    csel    x4, x4, x5, eq
    bl      puts
    mov     x24, #21               /* T0SZ=21 => 43-bit TTBR0 */
    b       layout_config
layout_43:
    adr     x4, layout43_no
    adr     x5, layout43_yes
    cmp     x25, #0
    csel    x4, x4, x5, eq
    bl      puts
    b       layout_finish
layout_failed:
    adr     x4, layout_fail_text
    bl      puts
layout_finish:
    adr     x4, layout_end_text
    bl      puts
layout_done:
#endif
#endif

    /* QEMU virt normally uses PSCI over HVC at EL1. If not, the host
     * timeout terminates this tiny guest after the completion marker. */
    mrs     x0, CurrentEL
    cmp     x0, #4
    b.ne    halt
    mov     x0, #8
    movk    x0, #0x8400, lsl #16
    hvc     #0
halt:
    wfe
    b       halt

/* x4: NUL-terminated string. No stack or writable memory required. */
puts:
    ldrb    w7, [x4], #1
    cbz     w7, puts_end
1:  ldr     w8, [x20, #0x18]
    tbnz    w8, #5, 1b
    str     w7, [x20]
    b       puts
puts_end:
    ret

/* x5: register value, printed as 16 lowercase hexadecimal digits. */
hex64:
    mov     w6, #60
2:  lsrv    x7, x5, x6
    and     w7, w7, #0xf
    cmp     w7, #10
    add     w8, w7, #48
    add     w9, w7, #87
    csel    w7, w8, w9, lo
3:  ldr     w8, [x20, #0x18]
    tbnz    w8, #5, 3b
    str     w7, [x20]
    subs    w6, w6, #4
    b.pl    2b
    ret

begin:      .asciz "CYBERT CPU ID BEGIN\n"
currentel:  .asciz "CurrentEL="
midr:       .asciz "MIDR_EL1="
mmfr0:      .asciz "ID_AA64MMFR0_EL1="
mmfr2:      .asciz "ID_AA64MMFR2_EL1="
isar1:      .asciz "ID_AA64ISAR1_EL1="
isar2:      .asciz "ID_AA64ISAR2_EL1="
newline:    .asciz "\n"
done:       .asciz "CYBERT CPU ID END\n"
#ifdef CYBERT_STANDALONE_PAC
pac_begin:     .asciz "CYBERT PAC BEGIN\n"
pac_pass_text: .asciz "CYBERT PAC ROUNDTRIP OK\n"
pac_fail_text: .asciz "CYBERT PAC ROUNDTRIP FAILED\n"
pac_skip_text: .asciz "CYBERT PAC UNSUPPORTED CONTEXT\n"
pac_end:       .asciz "CYBERT PAC END\n"
#ifdef CYBERT_VA_LAYOUT
layout_begin_text: .asciz "CYBERT VA LAYOUT BEGIN\n"
layout38_yes: .asciz "CYBERT VA38 OVERLAP\n"
layout38_no:  .asciz "CYBERT VA38 NO-OVERLAP\n"
layout43_yes: .asciz "CYBERT VA43 OVERLAP\n"
layout43_no:  .asciz "CYBERT VA43 NO-OVERLAP\n"
layout_fail_text: .asciz "CYBERT VA LAYOUT FAILED\n"
layout_end_text: .asciz "CYBERT VA LAYOUT END\n"
#endif
#endif
    .balign 16
image_end:
