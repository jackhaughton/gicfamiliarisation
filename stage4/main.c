// Stage 4: Run and poll a 1-second timer.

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
    return v >> 2;      // the exception level is in bits [3:2]
}

static uint64_t freq;

static void read_timer_freq(void) {
    uint64_t v;
    // Get timer frequency and store
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    freq = v;
}

static void reset_timer(void) {
    uint64_t v = freq;
    // Set timer to 1 second
    __asm__ volatile("msr cntp_tval_el0, %0" :: "r"(v));
    __asm__ ("isb");
}

static void program_timer(void) {
    read_timer_freq();
    uart_puts("Timer frequency is ");
    uart_put_hex(freq, 32);
    uart_puts("\n");
    // Enable timer (bit 0); disable interrupts (bit 1 - set to mask)
    __asm__ ("mov x0, #3");
    __asm__ ("msr cntp_ctl_el0, x0");
    reset_timer();
}

static void poll_timer(void) {
    uint64_t v;
    // Get timer state
    __asm__ volatile("mrs %0, cntp_ctl_el0" : "=r"(v));
    if (!(v & 4))
        return;
    uart_puts("Timer fired\n");
    // Set timer to 1 second
    reset_timer();
}

void main(void)
{
    uart_puts("Hello from bare-metal AArch64\n");
    uart_puts("CurrentEL = EL");
    uart_putc('0' + (char)read_current_el());   // a single digit, 0 to 3
    uart_puts("\n");
    program_timer();

    while (1) {
        poll_timer();
    }
}
