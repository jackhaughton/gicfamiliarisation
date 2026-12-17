// Stage 1: minimal AArch64 start-up for QEMU "virt".
// QEMU loads the ELF and jumps to _start with the MMU off, in EL1
// (with default machine options), caches off, one CPU running.

    .section .text.boot
    .global _start
    .global park_cpu
_start:
    // Set up the stack.
    ldr     x0, =__stack_top
    mov     sp, x0

    // Zero .bss (8 bytes at a time; the linker script keeps it 8-byte aligned).
    ldr     x0, =__bss_start
    ldr     x1, =__bss_end
1:  cmp     x0, x1
    b.hs    2f
    str     xzr, [x0], #8
    b       1b

    // Hand over to C.
2:  bl      main

    // If main ever returns, park the CPU.
park_cpu:
3:  wfe
    b       3b
