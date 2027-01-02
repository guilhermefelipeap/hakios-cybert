/* Minimal Linux AArch64 PID 1 for the disposable initramfs. No shell, no disk.
 * openat + finit_module + close + reboot(POWER_OFF). */
.text
.global _start
_start:
    mov x0, #-100
    adr x1, module_path
    mov x2, #0
    mov x3, #0
    mov x8, #56
    svc #0
    tbnz x0, #63, fail
    mov x19, x0
    adr x1, empty
    mov x2, #0
    mov x8, #273
    svc #0
    mov x20, x0
    mov x0, x19
    mov x8, #57
    svc #0
    cbnz x20, fail
    mov x0, #1
    adr x1, success_msg
    mov x2, #success_len
    b write_msg
fail:
    mov x0, #1
    adr x1, fail_msg
    mov x2, #fail_len
write_msg:
    mov x8, #64
    svc #0
    ldr w0, =0xfee1dead
    ldr w1, =672274793
    ldr w2, =0x4321fedc
    mov x3, #0
    mov x8, #142
    svc #0
    /* Never return from PID 1; the host has a bounded timeout. */
1:  mov x8, #124
    svc #0
    b 1b
module_path: .asciz "/cybert_edu_dma.ko"
empty: .asciz ""
success_msg: .ascii "CYBERT SMMU INIT module_loaded=1\n"
.equ success_len, . - success_msg
fail_msg: .ascii "CYBERT SMMU FAIL reason=module-load\n"
.equ fail_len, . - fail_msg
