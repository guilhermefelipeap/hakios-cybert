/*
 * qemu_stage2_stub.S — Minimal AArch64 _FVH stage-2 UEFI handoff test stub.
 *
 * Carries an authentic EFI_FIRMWARE_VOLUME_HEADER "_FVH" signature at byte
 * offset 40 and branches at offset 0 to qemu_stage2_c_entry(x0 = &cybert_handoff).
 * Used ONLY in QEMU CI (-DSTAGE1_QEMU_PL011=1) to prove stage1_jump_uefi()
 * transfers control and preserves the CYB1 handoff struct in x0.
 */

    .section .text, "ax"
    .balign 64
    .global qemu_stage2_fvh
    .global qemu_stage2_fvh_end

qemu_stage2_fvh:
    b       qemu_stage2_c_entry         /* offset 0: AArch64 FV entry branch */
    .space  36, 0                       /* offset 4..39: zero vector / FS GUID */
    .ascii  "_FVH"                      /* offset 40..43: EFI_FVH_SIGNATURE */
    .space  20, 0                       /* offset 44..63: rest of 64B header */
qemu_stage2_fvh_end:
