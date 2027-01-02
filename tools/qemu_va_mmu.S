/* Disposable QEMU virt guest: real 4 KiB tables, TTBR0=43/TTBR1=38 bits.
 * No XNU, disk, firmware, or system images. Synthetic pointers only. */
.section .text, "ax"
.global _image_start
_image_start:
    b boot
    .word 0
    .quad 0
    .quad image_end - _image_start
    .quad 0xa
    .quad 0
    .quad 0
    .quad 0
    .ascii "ARM\x64"
    .word 0
boot:
    msr daifset, #0xf
    mov x20, #0x09000000
    mrs x0, CurrentEL
    cmp x0, #4
    b.ne halt
    mrs x0, SCTLR_EL1
    tbnz x0, #0, halt
    adr x1, vectors
    msr VBAR_EL1, x1
    isb
    adr x4, begin_text
    bl puts
    /* All tables are 4 KiB aligned; the low 43-bit root starts at L0. */
    adr x1, root0
    adr x2, low_l1
    orr x3, x2, #3
    str x3, [x1]
    str x3, [x1, #8]             /* another TTBR0 alias above 38-bit range */
    mov x3, #0x601                 /* device, AF, outer-shareable */
    movk x3, #0x0060, lsl #48     /* PXN/UXN */
    str x3, [x2]                 /* low L1[0]: UART-containing block */
    mov x3, #0x40000000
    add x3, x3, #0x705            /* normal WB, AF, inner-shareable */
    str x3, [x2, #8]             /* L1[1]: identity RAM block */
    adr x2, root1                 /* high 38-bit root starts at L1 */
    str x3, [x2, #8]             /* high alias of same RAM */
    dsb sy
    msr TTBR0_EL1, x1
    msr TTBR1_EL1, x2
    mov x1, #0xff00               /* Attr0=device nGnRnE, Attr1=WB */
    msr MAIR_EL1, x1
    movz x1, #0x3515              /* T0SZ=21, TG0=4 KiB */
    movk x1, #0xb51a, lsl #16     /* T1SZ=26, TG1=4 KiB */
    movk x1, #0x22, lsl #32       /* 40-bit IPS, TBI0 */
    msr TCR_EL1, x1
    isb
    tlbi vmalle1
    dsb sy
    isb
    mrs x2, TCR_EL1
    cmp x2, x1
    b.ne fail
    mov x1, #0x5a3c              /* disposable synthetic DA key */
    msr APDAKeyLo_EL1, x1
    mvn x1, x1
    msr APDAKeyHi_EL1, x1
    mrs x0, SCTLR_EL1
    orr x0, x0, #(1 << 27)       /* EnDA */
    orr x0, x0, #1               /* M */
    msr SCTLR_EL1, x0
    isb
    mrs x0, SCTLR_EL1
    tbz x0, #0, fail
    adr x21, test_value
    movz x22, #0xffc0, lsl #32
    movk x22, #0xffff, lsl #48
    orr x22, x22, x21            /* canonical TTBR1 alias */
    ldr x23, [x21]
    ldr x24, [x22]
    cmp x23, x24
    b.ne fail
    mov x24, #0x5931
    cmp x23, x24
    b.ne fail
    orr x27, x21, #(1 << 39)     /* second user-range alias, above 38 bits */
    ldr x23, [x27]
    cmp x23, x24
    b.ne fail
    /* Check both aliases actually access the same writable RAM. */
    mov x24, #0x4262
    str x24, [x22]
    dsb sy
    ldr x23, [x21]
    cmp x23, x24
    b.ne fail
    ldr x23, [x27]
    cmp x23, x24
    b.ne fail
    adr x4, mapping_text
    bl puts
    mov x10, #0
    mov x25, #0
    mov x26, #0
round:
    mov x8, x27                  /* sign the expanded TTBR0 alias */
    pacda x8, x10
    cmp x8, x27
    cset x14, ne
    orr x25, x25, x14
    and x14, x8, #0x7fffffffff8
    and x15, x27, #0x7fffffffff8
    cmp x14, x15
    b.ne fail                     /* no mask overlap expected at 43 bits */
    autda x8, x10
    cmp x8, x27
    b.ne fail
    ldr x14, [x8]               /* only use authenticated pointer */
    cmp x14, x24
    b.ne fail
    mov x8, x22
    pacda x8, x10
    cmp x8, x22
    cset x14, ne
    orr x26, x26, x14
    autda x8, x10
    cmp x8, x22
    b.ne fail
    ldr x14, [x8]
    cmp x14, x24
    b.ne fail
    add x10, x10, #1
    cmp x10, #32
    b.lo round
    cbz x25, fail
    cbz x26, fail
    adr x4, pass_text
    bl puts
    b finish
fail:
    adr x4, fail_text
    bl puts
finish:
    adr x4, end_text
    bl puts
    mov x0, #8
    movk x0, #0x8400, lsl #16
    hvc #0
halt:
    wfe
    b halt
puts:
    ldrb w7, [x4], #1
    cbz w7, puts_end
1:  ldr w8, [x20, #0x18]
    tbnz w8, #5, 1b
    str w7, [x20]
    b puts
puts_end:
    ret
begin_text: .asciz "CYBERT VA MMU BEGIN\n"
mapping_text: .asciz "CYBERT VA MMU ALIASES OK\n"
pass_text: .asciz "CYBERT VA MMU PAC BOTH OK; VA43 NO-OVERLAP\n"
fail_text: .asciz "CYBERT VA MMU FAILED\n"
end_text: .asciz "CYBERT VA MMU END\n"
.balign 8
test_value: .quad 0x5931
.balign 2048
vectors:
.rept 16
    b fail
    .space 124
.endr
.balign 4096
root0: .space 4096
low_l1: .space 4096
root1: .space 4096
.balign 16
image_end:
