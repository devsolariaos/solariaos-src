/* linker.ld - SolariaOS kernel, loaded by the boot sector at 0x10000 */
ENTRY(kernel_main)

SECTIONS
{
    . = 0x10000;

    /* kernel_main lives in .text.entry so it is the very first byte */
    .text : {
        *(.text.entry)
        *(.text .text.*)
    }

    .rodata : {
        *(.rodata .rodata.*)
    }

    .data : {
        *(.data .data.*)
    }

    _bss_start = .;
    .bss : {
        *(.bss .bss.*)
        *(COMMON)
    }
    _bss_end = .;

    /DISCARD/ : {
        *(.comment)
        *(.eh_frame)
        *(.note*)
    }
}
