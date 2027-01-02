/* Standalone diagnostic of architectural PAC in an ARM64e EL0 process.
 * No shared cache, dynamic linker or security policy changes. */
.text
.p2align 2
.globl _start
_start:
    adr x19, Ltarget
    mov x20, #0x1234
    mov x25, #8
    mov x26, #0
Lround:
    mov x21, x19
    mov x22, x19
    mov x23, x19
    mov x24, x19
    pacia x21, x20
    pacib x22, x20
    pacda x23, x20
    pacdb x24, x20
    /* The original cache caller uses this packed-field mask. Compare
     * only synthetic values; never dereference or use the masked result
     * for authentication. Normal AUTDA validation remains mandatory. */
    and x28, x23, #0x7fffffffff8
    and x9, x19, #0x7fffffffff8
    cmp x28, x9
    cset x9, ne
    orr x26, x26, x9, lsl #4 /* overlap observation, separate from four roundtrip flags */
    cmp x21, x19
    orr x28, x26, #1
    csel x26, x28, x26, ne
    cmp x22, x19
    orr x28, x26, #2
    csel x26, x28, x26, ne
    cmp x23, x19
    orr x28, x26, #4
    csel x26, x28, x26, ne
    cmp x24, x19
    orr x28, x26, #8
    csel x26, x28, x26, ne
    mov x27, #16
Lsyscalls:
    mov x16, #20 /* getpid */
    svc #0x80
    b.cs Lfail
    subs x27, x27, #1
    b.ne Lsyscalls
    autia x21, x20
    autib x22, x20
    autda x23, x20
    autdb x24, x20
    cmp x21, x19
    b.ne Lfail
    cmp x22, x19
    b.ne Lfail
    cmp x23, x19
    b.ne Lfail
    cmp x24, x19
    b.ne Lfail
    add x20, x20, #1
    subs x25, x25, #1
    b.ne Lround
    and x28, x26, #15
    cmp x28, #15
    b.ne Lfail
    tbz x26, #4, Lno_overlap
    adr x1, Lpass_overlap_msg
    adr x2, Lpass_overlap_end
    b Lpass
Lno_overlap:
    adr x1, Lpass_msg
    adr x2, Lpass_end
Lpass:
    sub x2, x2, x1
    mov x19, #0
    b Lprint
Lfail:
    adr x1, Lfail_msg
    adr x2, Lfail_end
    sub x2, x2, x1
    mov x19, #1
Lprint:
    mov x0, #1
    mov x16, #4 /* write */
    svc #0x80
    b.cs Lwrite_failed
    cmp x0, x2
    b.eq Lexit
Lwrite_failed:
    mov x19, #2
Lexit:
    mov x0, x19
    mov x16, #1 /* exit */
    svc #0x80
    brk #1
Ltarget:
    nop
Lpass_msg:
    .ascii "EL0-PAC-PASS (IA/IB/DA/DB across 128 getpid calls)\n"
    .ascii "EL0-PAC-LAYOUT: NO-OVERLAP-OBSERVED (synthetic DA)\n"
Lpass_end:
Lpass_overlap_msg:
    .ascii "EL0-PAC-PASS (IA/IB/DA/DB across 128 getpid calls)\n"
    .ascii "EL0-PAC-LAYOUT: OVERLAP-OBSERVED (synthetic DA)\n"
Lpass_overlap_end:
Lfail_msg:
    .ascii "EL0-PAC-FAIL\n"
Lfail_end:
