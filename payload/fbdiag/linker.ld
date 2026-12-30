/*
 * Position-independent linker script for cybert Phase 2 diagnostic payload (fbdiag).
 * Linked with -pie so MT6897 GKI LK can load the Image at ANY physical address.
 * start.S applies R_AARCH64_RELATIVE entries in .rela.dyn before entering C.
 */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_image_start)

SECTIONS
{
    . = 0x0;
    _image_start = .;

    .text.boot : {
        KEEP(*(.text.boot))
    }

    .text : ALIGN(16) {
        *(.text .text.*)
    }

    .rodata : ALIGN(16) {
        *(.rodata .rodata.*)
    }

    . = ALIGN(8);
    __rela_start = .;
    .rela.dyn : {
        *(.rela.dyn)
        *(.rela.*)
    }
    __rela_end = .;

    .data : ALIGN(16) {
        *(.data .data.*)
        *(.got .got.*)
    }

    . = ALIGN(16);
    __bss_start = .;
    .bss (NOLOAD) : {
        *(.bss .bss.*)
        *(COMMON)
    }
    . = ALIGN(16);
    __bss_end = .;

    . = ALIGN(4096);
    __stack_bottom = .;
    . += 0x10000; /* 64 KiB stack */
    __stack_top = .;

    . = ALIGN(4096);
    _image_end = .;

    /DISCARD/ : {
        *(.comment)
        *(.note*)
        *(.eh_frame*)
        *(.dynamic)
        *(.dynsym)
        *(.dynstr)
        *(.hash)
        *(.gnu.hash)
    }
}
