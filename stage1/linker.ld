/* Stage 1 linker script for QEMU "virt".
   RAM starts at 0x40000000. For bare-metal guests QEMU puts the device
   tree at the start of RAM, so the image is linked higher up. */

ENTRY(_start)

SECTIONS
{
    . = 0x40080000;

    .text : {
        KEEP(*(.text.boot))     /* start-up code first */
        *(.text*)
    }

    .rodata : { *(.rodata*) }

    .data : { *(.data*) }

    . = ALIGN(8);
    __bss_start = .;
    .bss : { *(.bss*) *(COMMON) }
    . = ALIGN(8);
    __bss_end = .;

    /* 64 KB stack above the image; the stack grows downwards. */
    . = ALIGN(16);
    . += 0x10000;
    __stack_top = .;
}
