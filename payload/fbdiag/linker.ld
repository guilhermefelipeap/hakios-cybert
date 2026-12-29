/*
 * Linker script for cybert Phase 2 diagnostic payload (fbdiag).
 * Base address matches vendor_boot.img v4 kernel_addr (0x40000000),
 * text_offset = 0x0. Code is compiled PIC/PIE-safe where possible.
 */

OUTPUT_FORMAT("elf64-littleaarch64")
OUTPUT_ARCH(aarch64)
ENTRY(_image_start)

SECTIONS
{
    . = 0x40000000;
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

    .data : ALIGN(16) {
        *(.data .data.*)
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
    }
}
