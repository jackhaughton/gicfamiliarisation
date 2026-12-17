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

    // Set up the vtable.
    ldr     x0, =irq_vtable
    msr     vbar_el1, x0
    isb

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

    .macro SAVE_CONTEXT
    sub     sp, sp, #272
    stp     x0,  x1,  [sp, #16 * 0]
    stp     x2,  x3,  [sp, #16 * 1]
    stp     x4,  x5,  [sp, #16 * 2]
    stp     x6,  x7,  [sp, #16 * 3]
    stp     x8,  x9,  [sp, #16 * 4]
    stp     x10, x11, [sp, #16 * 5]
    stp     x12, x13, [sp, #16 * 6]
    stp     x14, x15, [sp, #16 * 7]
    stp     x16, x17, [sp, #16 * 8]
    stp     x18, x19, [sp, #16 * 9]
    stp     x20, x21, [sp, #16 * 10]
    stp     x22, x23, [sp, #16 * 11]
    stp     x24, x25, [sp, #16 * 12]
    stp     x26, x27, [sp, #16 * 13]
    stp     x28, x29, [sp, #16 * 14]
    mrs     x0, elr_el1
    mrs     x1, spsr_el1
    stp     x30, x0,  [sp, #16 * 15]
    str     x1,       [sp, #16 * 16]
    .endm

    .macro RESTORE_CONTEXT
    ldp     x30, x0,  [sp, #16 * 15]
    ldr     x1,       [sp, #16 * 16]
    msr     elr_el1, x0
    msr     spsr_el1, x1
    ldp     x0,  x1,  [sp, #16 * 0]
    ldp     x2,  x3,  [sp, #16 * 1]
    ldp     x4,  x5,  [sp, #16 * 2]
    ldp     x6,  x7,  [sp, #16 * 3]
    ldp     x8,  x9,  [sp, #16 * 4]
    ldp     x10, x11, [sp, #16 * 5]
    ldp     x12, x13, [sp, #16 * 6]
    ldp     x14, x15, [sp, #16 * 7]
    ldp     x16, x17, [sp, #16 * 8]
    ldp     x18, x19, [sp, #16 * 9]
    ldp     x20, x21, [sp, #16 * 10]
    ldp     x22, x23, [sp, #16 * 11]
    ldp     x24, x25, [sp, #16 * 12]
    ldp     x26, x27, [sp, #16 * 13]
    ldp     x28, x29, [sp, #16 * 14]
    add     sp, sp, #272
    .endm

unhandled_entry:
    b       unhandled_exc

sync_entry:
    SAVE_CONTEXT
    bl      sync_exc_handler
    RESTORE_CONTEXT
    eret

irq_entry:
    SAVE_CONTEXT
    bl      irq_exc_handler
    RESTORE_CONTEXT
    eret

    .macro ventry target
    .align 7
    b       \target
    .endm

.align 11

irq_vtable:
    // Current EL, SP_EL0
    ventry unhandled_entry      // 0x000 sync
    ventry unhandled_entry      // 0x080 IRQ
    ventry unhandled_entry      // 0x100 FIQ
    ventry unhandled_entry      // 0x180 SError
    // Current EL, SP_ELx
    ventry sync_entry           // 0x200
    ventry irq_entry            // 0x280
    ventry unhandled_entry      // 0x300
    ventry unhandled_entry      // 0x380
    // Lower EL, AArch64
    ventry unhandled_entry      // 0x400
    ventry unhandled_entry      // 0x480
    ventry unhandled_entry      // 0x500
    ventry unhandled_entry      // 0x580
    // Lower EL, AArch32
    ventry unhandled_entry      // 0x600
    ventry unhandled_entry      // 0x680
    ventry unhandled_entry      // 0x700
    ventry unhandled_entry      // 0x780
