CROSS  ?= aarch64-linux-gnu-
CC      = $(CROSS)gcc
LD      = $(CROSS)ld

# -mgeneral-regs-only stops the compiler using FP/SIMD registers, which
# would trap until the FP/SIMD enable bits are set in CPACR_EL1.
CFLAGS  = -O2 -g -Wall -Wextra -ffreestanding -fno-pic -mgeneral-regs-only
ASFLAGS = -g
LDFLAGS = -nostdlib -T linker.ld

OBJS = start.o main.o

kernel.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.S
	$(CC) $(ASFLAGS) -c $< -o $@

run: kernel.elf
	qemu-system-aarch64 -machine virt,gic-version=3 -cpu cortex-a57 \
	    -nographic -kernel kernel.elf

# Wait for GDB on localhost:1234 (Ctrl-A then X quits QEMU).
debug: kernel.elf
	qemu-system-aarch64 -machine virt,gic-version=3 -cpu cortex-a57 \
	    -nographic -kernel kernel.elf -S -s

clean:
	rm -f *.o kernel.elf

.PHONY: run debug clean
