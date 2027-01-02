/* AArch64 Linux userspace virtual-address observation. Each mapping is
 * anonymous/private, one 4 KiB page, and never replaces an existing mapping.
 * No privileged register writes and no inference of the live EL1 TCR.
 */
.text
.globl _start
.p2align 2
_start:
    adr x19, addresses
    mov x20, #4
    adr x21, labels
    mov x22, #0
next:
    ldr x23, [x19], #8
    ldr x1, [x21], #8
    mov x2, #11
    bl write_text
    /* mmap(addr, len, PROT_READ|PROT_WRITE,
     * MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE, -1, 0) */
    mov x0, x23
    mov x1, #4096
    mov x2, #3
    mov x3, #0x22
    movk x3, #0x10, lsl #16
    mov x4, #-1
    mov x5, #0
    mov x8, #222
    svc #0
    cmn x0, #4095
    b.cs unavailable
    mov x24, x0
    cmp x24, x23
    b.ne wrong_address
    /* A synthetic read/write verifies the successful new mapping. */
    mov x9, #0x5a5a
    str x9, [x24]
    ldr x10, [x24]
    cmp x9, x10
    b.ne memory_error
    bl unmap
    cbnz x0, cleanup_error
    adr x1, mapped
    mov x2, #(mapped_end-mapped)
    b report
wrong_address:
    bl unmap
    cbnz x0, cleanup_error
    adr x1, different
    mov x2, #(different_end-different)
    b report
unavailable:
    adr x1, no_mapping
    mov x2, #(no_mapping_end-no_mapping)
    b report
memory_error:
    bl unmap
cleanup_error:
    mov x22, #1
    adr x1, bad
    mov x2, #(bad_end-bad)
report:
    bl write_text
    subs x20, x20, #1
    b.ne next
    mov x0, x22
    mov x8, #93
    svc #0
    brk #0
unmap:
    mov x0, x24
    mov x1, #4096
    mov x8, #215
    svc #0
    ret
write_text:
    mov x0, #1
    mov x8, #64
    svc #0
    cmp x0, x2
    b.eq 1f
    mov x22, #1
1:  ret
.p2align 3
addresses:
    .quad 0x0000000100000000 /* control, below bit 38 */
    .quad 0x0000004000000000 /* bit 38 */
    .quad 0x0000040000000000 /* bit 42 */
    .quad 0x0000080000000000 /* bit 43 */
labels:
    .quad label0, label1, label2, label3
label0: .ascii "VA bit32:  "
label1: .ascii "VA bit38:  "
label2: .ascii "VA bit42:  "
label3: .ascii "VA bit43:  "
mapped: .ascii "EXACT MAPPED; READ/WRITE OK\n"
mapped_end:
different: .ascii "DIFFERENT ADDRESS; NOT CONFIRMED\n"
different_end:
no_mapping: .ascii "MMAP REJECTED; NOT CONFIRMED\n"
no_mapping_end:
bad: .ascii "MEMORY OR CLEANUP ERROR\n"
bad_end:
.section .note.GNU-stack,"",%progbits
