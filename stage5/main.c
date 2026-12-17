// Stage 1: print a message and the current exception level over the PL011 UART.
#include <stdint.h>

// Base address of the PL011 UART on the QEMU "virt" machine,
// taken from the device tree (pl011@9000000).
#define UART_BASE   0x09000000UL
#define UART_DR     (*(volatile uint32_t *)(UART_BASE + 0x00))  // data register
#define UART_FR     (*(volatile uint32_t *)(UART_BASE + 0x18))  // flag register
#define UART_FR_TXFF (1u << 5)                                  // transmit FIFO full

// Base addresses and registers for the GIC
#define GICD_BASE   0x08000000UL
#define GICD_CTLR   (*(volatile uint32_t *)(GICD_BASE + 0x00))
#define GICD_PIDR2   (*(volatile uint32_t *)(GICD_BASE + 0xFFE8))

#define GICR_RD_BASE   0x080A0000UL
#define GICR_WAKER  (*(volatile uint32_t *)(GICR_RD_BASE + 0x14))

#define GICR_SGI_BASE   GICR_RD_BASE + 0x10000UL
#define GICR_IGROUPR0 (*(volatile uint32_t *)(GICR_SGI_BASE + 0x0080))
#define GICR_ISENABLER0_EL1 (*(volatile uint32_t *)(GICR_SGI_BASE + 0x100))
#define GICR_ISPENDR0 (*(volatile uint32_t *)(GICR_SGI_BASE + 0x200))
#define GICR_IPRIORITYR7 (*(volatile uint32_t *)(GICR_SGI_BASE + 0x400 + 4*7))
#define GICR_IGRPMODR0 (*(volatile uint32_t *)(GICR_SGI_BASE + 0x0D00))

// UART helper functions
// ---------------------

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

// Common register read helper functions
// -------------------------------------

static uint64_t read_current_el(void)
{
    uint64_t v;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(v));
    return v >> 2;      // the exception level is in bits [3:2]
}

// Timer handling
// --------------

static uint64_t freq;

static void read_timer_freq(void) {
    uint64_t v;
    // Get timer frequency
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
    // Enable timer (bit 0); enable interrupts (bit 1 clear)
    __asm__ ("mov x0, #1");
    __asm__ ("msr cntp_ctl_el0, x0");
    reset_timer();
}

// Exception handling
// ------------------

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

static int irq_count = 0;
void irq_exc_handler(void) {
    uint64_t v;
    uart_puts("IRQ exception handler called [");
    uart_put_hex(irq_count++, 32);
    uart_puts("]\n");
    // Read the INTID and acknowledge it
    __asm__ volatile("mrs %0, icc_iar1_el1" : "=r"(v));
    __asm__ volatile("msr icc_eoir1_el1, %0" :: "r"(v));
    uart_puts("  INTID = ");
    uart_put_hex(v, 24);
    uart_puts("\n");
    print_exc_registers();
    // Reset the timer so we aren't called incessantly
    reset_timer();
}

void unhandled_exc(void) {
    uart_puts("Unhandled exception!\n");
    __asm__("b park_cpu");
}

// GIC initialisation code
// -----------------------

static int enable_gic(void) {
    uint64_t v;

    // DISTRIBUTOR SETUP
    // -----------------

    // Assert that we have a GICv3 (sanity check)
    if (((GICD_PIDR2 >> 4) & 3) == 3) {
        uart_puts("Found GICR v3.\n");
    }
    else {
        uart_puts("Did not find GICR v3.\n");
        return 0;
    }

    // Check whether we have one or two security states.
    int secure_onestate = (GICD_CTLR & (1<<6));

    // Enable Group 1 non-secure interrupts, and set ARE bits
    uint32_t ctlr_v = secure_onestate ? 0x12 : 0x32;

    GICD_CTLR |= ctlr_v;
    if ((GICD_CTLR & ctlr_v) != ctlr_v) {
        uart_puts("Failed to set GICD_CTLR: ");
        uart_put_hex(GICD_CTLR & ctlr_v, 8);
        uart_puts("\n");
        return 0;
    }

    // REDISTRIBUTOR SETUP
    // -------------------

    // Set our timer interrupt to non-secure Group 1.
    // If we have two security states, we need to specify
    // non-secure group 1.
    if (!secure_onestate) {
        GICR_IGRPMODR0 &= ~(1 << 30);
        if (GICR_IGRPMODR0 & (1<<30)) {
            uart_puts("Failed to set GICR_IGRPMODR0\n");
            return 0;
        }
    }
    // Always need to set IGROUPR0 even if there is only
    // one security state.
    GICR_IGROUPR0 |= (1 << 30);
    if (!(GICR_IGROUPR0 & (1<<30))) {
        uart_puts("Failed to set GICR_IGROUPR0\n");
        return 0;
    }

    // Enable timer interrupt at the redistributor
    GICR_ISENABLER0_EL1 = 1 << 30;
    if (!(GICR_ISENABLER0_EL1 & (1<<30))) {
        uart_puts("Failed to set GICR_ISENABLER0_EL1\n");
        return 0;
    }
    // Set priority to maximum
    GICR_IPRIORITYR7 &= 0xFF00FFFF;
    if ((GICR_IPRIORITYR7 & 0x00FF0000) != 0) {
        uart_puts("Failed to set priority\n");
        return 0;
    }

    // Signal that the processor is online by clearing everything
    GICR_WAKER &= ~ 0x02;
    // Poll for ChildrenAsleep being zero
    uart_puts("Polling redistributor interface...\n");
    while (GICR_WAKER & 4) {}
    uart_puts("Redistributor interface active\n");

    // INTERRUPT CONTROLLER SETUP
    // --------------------------

    // Set SRE bit to enable access to the registers
    v = 0x01;
    __asm__ volatile("msr icc_sre_el1, %0" :: "r"(v));
    __asm__ volatile("mrs %0, icc_sre_el1" : "=r"(v));
    if (!(v & 1)) {
        uart_puts("Failed to set SRE bit\n");
        return 0;
    }
    
    // Enable group 1 interrupts
    v = 0x01;
    __asm__ volatile("msr icc_igrpen1_el1, %0" :: "r"(v));
    __asm__ volatile("mrs %0, icc_igrpen1_el1" : "=r"(v));
    if (!(v & 1)) {
        uart_puts("Failed to enable group 1 interrupts\n");
        return 0;
    }

    // Get number of implemented bits in the priority mask
    __asm__ volatile("mrs %0, icc_ctlr_el1" : "=r"(v));
    int num_bits_implemented = ((v >> 8) & 7) + 1;
    // Low bits are unimplemented
    uint64_t expected_read = ((1 << num_bits_implemented) - 1) << (8 - num_bits_implemented);

    // Set priority mask
    v = 0xFF;
    __asm__ volatile("msr icc_pmr_el1, %0" :: "r"(v));
    __asm__ volatile("mrs %0, icc_pmr_el1" : "=r"(v));
    if ((v & 0xFF) != expected_read) {
        uart_puts("Failed to set priority mask\n");
        return 0;
    }
    
    // Set EOI mode to priority drop and deactivation
    __asm__ volatile("mrs %0, icc_ctlr_el1" : "=r"(v));
    if (v & 2) {
        v &= ~2;
        __asm__ volatile("msr icc_ctlr_el1, %0" :: "r"(v));
    }
    __asm__ volatile("mrs %0, icc_ctlr_el1" : "=r"(v));
    if (v & 2) {
        uart_puts("Failed to set EOI mode\n");
        return 0;
    }

    // GLOBAL IRQ ENABLE
    // -----------------

    // Enable IRQs
    __asm__ volatile("msr daifclr, #2");
    __asm__ volatile("mrs %0, daif" : "=r"(v));
    if (v & (1 << 7)) {
        uart_puts("Failed to enable IRQs\n");
        return 0;
    }
    __asm__ ("isb");
    return 1;
}

void main(void)
{
    if (!enable_gic()) {
        return;
    }
    uart_puts("Hello from bare-metal AArch64\n");
    uart_puts("CurrentEL = EL");
    uart_putc('0' + (char)read_current_el());   // a single digit, 0 to 3
    uart_puts("\n");
    uart_puts("GICD has ");
    uart_puts((GICD_CTLR & (1 << 6)) ? "one" : "two");
    uart_puts(" security state(s).\n");
    program_timer();
}
