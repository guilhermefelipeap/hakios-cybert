/* Linux AArch64 EL0 diagnostic for selected architected ID registers.
 * Linux may emulate/sanitize these reads; no claim of direct EL1 access.
 * No PAC keys, control registers, privileged writes, or device identifiers.
 */
.text
.globl _start
_start:
    /* Keep the output buffer on the process stack. */
    sub sp, sp, #32
    mrs x19, ID_AA64MMFR0_EL1
    adr x1, name_mmfr0
    mov x2, #(name_mmfr0_end-name_mmfr0)
    bl report
    mrs x19, ID_AA64MMFR2_EL1
    adr x1, name_mmfr2
    mov x2, #(name_mmfr2_end-name_mmfr2)
    bl report
    mrs x19, ID_AA64ISAR1_EL1
    adr x1, name_isar1
    mov x2, #(name_isar1_end-name_isar1)
    bl report
    adr x1, done
    mov x2, #(done_end-done)
    bl write_text
    mov x0, #0
    b exit
report:
    /* Save LR across the two write calls. */
    stp x29, x30, [sp, #-16]!
    bl write_text
    add x3, sp, #16
    adr x4, digits
    mov x5, #60
1:
    lsr x6, x19, x5
    and x6, x6, #15
    ldrb w7, [x4, x6]
    strb w7, [x3], #1
    subs x5, x5, #4
    b.ge 1b
    mov w7, #10
    strb w7, [x3]
    add x1, sp, #16
    mov x2, #17
    bl write_text
    ldp x29, x30, [sp], #16
    ret
write_text:
    mov x0, #1
    mov x8, #64
    svc #0
    cmp x0, x2
    b.ne failed
    ret
failed:
    mov x0, #1
exit:
    mov x8, #93
    svc #0
    brk #0
digits: .ascii "0123456789abcdef"
name_mmfr0: .ascii "ID_AA64MMFR0_EL1=0x"
name_mmfr0_end:
name_mmfr2: .ascii "ID_AA64MMFR2_EL1=0x"
name_mmfr2_end:
name_isar1: .ascii "ID_AA64ISAR1_EL1=0x"
name_isar1_end:
done: .ascii "ANDROID CPU ID COMPLETE; EL0 VIEW ONLY\n"
done_end:
.section .note.GNU-stack,"",%progbits
