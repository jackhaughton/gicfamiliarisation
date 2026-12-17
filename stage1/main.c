// Stage 1: print a message and the current exception level over the PL011 UART.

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

static uint64_t read_current_el(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(v));
    return (v >> 2) & 3;      // the exception level is in bits [3:2]
}

void main(void)
{
    uart_puts("Hello from bare-metal AArch64\n");
    uart_puts("CurrentEL = EL");
    uart_putc('0' + (char)read_current_el());   // a single digit, 0 to 3
    uart_puts("\n");
}
