// Stage 3: Generate and handle a software interrupt.

#include <stdint.h>

// Base address of the PL011 UART on the QEMU "virt" machine,
// taken from the device tree (pl011@9000000).
#define UART_BASE   0x09000000UL
#define UART_DR     (*(volatile uint32_t *)(UART_BASE + 0x00))  // data register
#define UART_FR     (*(volatile uint32_t *)(UART_BASE + 0x18))  // flag register
#define UART_FR_TXFF (1u << 5)                                  // transmit FIFO full

static void uart_putc(char c)
{
    while (UART_FR & UART_FR_TXFF) {
        // wait for space in the transmit FIFO
    }
    UART_DR = (uint32_t)c;
}

static void uart_puts(const char *s)
{
    while (*s) {
        if (*s == '\n')
            uart_putc('\r');
        uart_putc(*s++);
    }
}

static void uart_put_hex(uint64_t v, int bits)
{
    uart_puts("0x");
    for (int shift = (bits - 1) & 60; shift >= 0; shift -= 4)
        uart_putc("0123456789abcdef"[(v >> shift) & 0xf]);
}

static uint64_t read_current_el(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(v));
    return (v >> 2) & 3;      // the exception level is in bits [3:2]
}

static void print_exc_registers(void) {
    uint64_t v;
    // Get and print the return address for the exception
    __asm__ volatile("mrs %0, elr_el1" : "=r"(v));
    uart_puts("ELR_EL1 = ");
    uart_put_hex(v, 64);
    uart_puts("\n");
    // Print some other informational fields
    __asm__ volatile("mrs %0, esr_el1" : "=r"(v));
    uart_puts("ESR_EL1:\n");
    uart_puts("  ISS2 = ");
    uart_put_hex((v >> 32) & 0xFFFFFFUL, 24);
    uart_puts("\n");
    uart_puts("  EC (Exception Class) = ");
    uart_put_hex((v >> 26) & 0x3FUL, 6);
    uart_puts("\n");
    uart_puts("  IL (Instruction Length) = ");
    uart_puts(((v >> 25) & 1) ? "32-bit" : "64-bit");
    uart_puts("\n");
    uart_puts("  ISS (Instruction Specific Syndrome) = ");
    uart_put_hex(v & 0x1FFFFFFUL, 25);
    uart_puts("\n");
}

void sync_exc_handler(void) {
    uart_puts("Synchronised exception handler called\n");
    print_exc_registers();
}

void irq_exc_handler(void) {
    uart_puts("IRQ exception handler called\n");
    print_exc_registers();
}

void unhandled_exc(void) {
    uart_puts("Unhandled exception!\n");
    __asm__("b park_cpu");
}

void main(void)
{
    uart_puts("Hello from bare-metal AArch64\n");
    uart_puts("CurrentEL = EL");
    uart_putc('0' + (char)read_current_el());   // a single digit, 0 to 3
    uart_puts("\n");
    uart_puts("Triggering exception...\n");
    __asm__("svc #4242");
    uart_puts("...returned from exception.\n");

}
