# GIC familiarisation project

*Jack Haughton, December 2026*

## Purpose

This repository contains code written to familiarise with the ARM GIC (Generic Interrupt Controller).
The code runs on a QEMU virt machine.

## Prerequisites

```
apt install qemu-system-arm gcc-aarch64-linux-gnu gdb-multiarch make git device-tree-compiler
```

## Running

From each stage directory:

```
make run
```

or to run with debugging enabled on port 1234:

```
make debug
```

## Stages

The code was written in a series of stages, each building on the last.

- **Stage 1:** Communicate over the UART.
    * Learned about the device tree and basic project structure.
- **Stage 2:** Debug stage 1 using GDB, connecting to QEMU as a remote target.
- **Stage 3:** Generate and handle a software interrupt.
    * Learned how to structure and enable a vector table, and how to generate an SVC.
- **Stage 4:** Set up and poll a timer; no interrupts yet.
    * Learned how to set up the Generic Timer and check it for expiry.
    * Bug fix: misunderstanding of inline assembly syntax: filled in knowledge gap.
- **Stage 5:** Build on stage 4 to receive the timeout interrupts through the GIC.
    * Learned about the structure of the GIC and the process for handling and acknowledging interrupts.
    * Used ARM documentation to access memory mapped registers.
    * Learned about interrupt groups and secure and insecure interrupts.
    * Bug fix: interrupts are masked when they have priority equal to the priority mask.
    * Bug fix: CNTP_CTL_EL0.IMASK = 1 masks the interrupt rather than enables it.
