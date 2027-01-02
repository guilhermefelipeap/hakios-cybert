/* Pure userspace AArch64/Linux diagnostic. Uses only a synthetic address,
 * validates authenticating its own signatures, and prints no keys/pointers.
 * Does not modify any system state, except its transient process execution.
 */
.text
.globl _start
.p2align 3
_start:
    adr x19, fixture
    mov x20, #0x1234
    mov x21, #128
    mov x22, #0
    mov x27, #0
1:
    mov x9, x19
    mov x10, x19
    mov x11, x19
    mov x12, x19
    pacia x9, x20
    pacib x10, x20
    pacda x11, x20
    pacdb x12, x20
    /* Require each instruction family to change the synthetic value at
     * least once, avoiding a false pass from all no-op operations. */
    cmp x9, x19
    cset x13, ne
    orr x27, x27, x13
    cmp x10, x19
    cset x13, ne
    orr x27, x27, x13, lsl #1
    cmp x11, x19
    cset x13, ne
    orr x27, x27, x13, lsl #2
    cmp x12, x19
    cset x13, ne
    orr x27, x27, x13, lsl #3
    /* Compare synthetic packed fields only; never dereference the result. */
    and x13, x11, #0x7fffffffff8
    and x14, x19, #0x7fffffffff8
    cmp x13, x14
    cset x15, ne
    orr x22, x22, x15
    /* Preserve signed values in callee-saved registers across a syscall. */
    mov x23, x9
    mov x24, x10
    mov x25, x11
    mov x26, x12
    mov x8, #172 /* Linux AArch64 getpid */
    svc #0
    autia x23, x20
    autib x24, x20
    autda x25, x20
    autdb x26, x20
    cmp x23, x19
    b.ne failed
    cmp x24, x19
    b.ne failed
    cmp x25, x19
    b.ne failed
    cmp x26, x19
    b.ne failed
    add x20, x20, #1
    subs x21, x21, #1
    b.ne 1b
    cmp x27, #15
    b.ne failed
    cbnz x22, overlap
    adr x1, pass_no_overlap
    mov x2, #(pass_no_overlap_end-pass_no_overlap)
    b print_success
overlap:
    adr x1, pass_overlap
    mov x2, #(pass_overlap_end-pass_overlap)
print_success:
    mov x19, #0
    b print
failed:
    adr x1, fail_text
    mov x2, #(fail_text_end-fail_text)
    mov x19, #1
print:
    mov x0, #1
    mov x8, #64 /* write */
    svc #0
    cmp x0, x2
    csel x0, x19, xzr, eq
    b.eq finished
    mov x0, #2
finished:
    mov x8, #93 /* exit */
    svc #0
    brk #0
.p2align 3
fixture:
    .quad 0
pass_no_overlap:
    .ascii "ANDROID EL0 PAC PASS; SYNTHETIC MASK NO-OVERLAP\n"
pass_no_overlap_end:
pass_overlap:
    .ascii "ANDROID EL0 PAC PASS; SYNTHETIC MASK OVERLAP\n"
pass_overlap_end:
fail_text:
    .ascii "ANDROID EL0 PAC FAIL\n"
fail_text_end:
.section .note.GNU-stack,"",%progbits
