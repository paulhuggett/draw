//===- cmake/zynq/startup.S -----------------------------------------------===//
//*      _             _                *
//*  ___| |_ __ _ _ __| |_ _   _ _ __   *
//* / __| __/ _` | '__| __| | | | '_ \  *
//* \__ \ || (_| | |  | |_| |_| | |_) | *
//* |___/\__\__,_|_|   \__|\__,_| .__/  *
//*                             |_|     *
//===----------------------------------------------------------------------===//
// SPDX-FileCopyrightText: Copyright © 2026 Paul Bowen-Huggett
// SPDX-License-Identifier: MIT
//
// Permission is hereby granted, free of charge, to any person obtaining
// a copy of this software and associated documentation files (the
// “Software”), to deal in the Software without restriction, including
// without limitation the rights to use, copy, modify, merge, publish,
// distribute, sublicense, and/or sell copies of the Software, and to
// permit persons to whom the Software is furnished to do so, subject to
// the following conditions:
//
// The above copyright notice and this permission notice shall be
// included in all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND,
// EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
// MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
// NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
// LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
// OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
// WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
//===----------------------------------------------------------------------===//
//
// Bare-metal start-up for running programs on QEMU's Zynq-7000 machine
// (xilinx-zynq-a9). QEMU loads the ELF and jumps to draw_zynq_reset, which
// prepares the Cortex-A9 and then branches to newlib's _start (from the
// rdimon semihosting library).
//
// The Cortex-A9 leaves reset with VFP/NEON disabled and the MMU off. With the
// MMU off, memory is Strongly-ordered and unaligned accesses fault, but GCC
// (and the prebuilt newlib) use them freely because ARMv7-A permits them in
// Normal memory. A flat 1:1 map is therefore set up in which DDR (the first
// 1GB) is Normal memory. The data cache is left off: QEMU doesn't model
// caches, and on real hardware it would first need to be invalidated.
//
// The exception vectors report the exception through semihosting and end the
// program with a failure status, so a fault doesn't hang the emulator.
//===----------------------------------------------------------------------===//

  .syntax unified
  .arm

// Semihosting operations.
#define SYS_WRITE0 0x04
#define SYS_EXIT 0x18
#define ADP_Stopped_RunTimeErrorUnknown 0x20023

// Translation-table section descriptor attributes.
#define SECTION 0x2               // A 1MB section
#define AP_FULL (0x3 << 10)       // Read/write at every privilege level
// TEX=001 C=1 B=1: Normal memory, write-back.
#define NORMAL_WB ((0x1 << 12) | (1 << 3) | (1 << 2))
#define XN (1 << 4)               // Execute never
#define DDR_SECTIONS 0x400        // The first 1GB of the address space

  .section .text.draw_zynq_reset, "ax", %progbits
  .global draw_zynq_reset
  .type draw_zynq_reset, %function
draw_zynq_reset:
  // Install the exception vectors.
  ldr r0, =draw_zynq_vectors
  mcr p15, 0, r0, c12, c0, 0  // VBAR

  // Allow access to CP10 and CP11 (VFP and NEON), then enable them.
  mrc p15, 0, r0, c1, c0, 2   // CPACR
  orr r0, r0, #(0xF << 20)
  mcr p15, 0, r0, c1, c0, 2
  isb
  mov r0, #(1 << 30)          // FPEXC.EN
  vmsr fpexc, r0

  // Build the flat translation table: DDR is Normal memory, the rest
  // Strongly-ordered and not executable.
  ldr r0, =draw_zynq_ttb
  mov r1, #0
  ldr r2, =(SECTION | AP_FULL | NORMAL_WB)
  ldr r3, =(SECTION | AP_FULL | XN)
1:
  cmp r1, #DDR_SECTIONS
  orrlo r4, r2, r1, lsl #20
  orrhs r4, r3, r1, lsl #20
  str r4, [r0, r1, lsl #2]
  add r1, r1, #1
  cmp r1, #0x1000
  blo 1b
  dsb

  mov r1, #0
  mcr p15, 0, r1, c2, c0, 2   // TTBCR: use TTBR0 for the whole address space
  mcr p15, 0, r0, c2, c0, 0   // TTBR0
  ldr r1, =0x55555555
  mcr p15, 0, r1, c3, c0, 0   // DACR: client access to every domain, so XN is honored
  mov r1, #0
  mcr p15, 0, r1, c8, c7, 0   // TLBIALL
  mcr p15, 0, r1, c7, c5, 0   // ICIALLU
  mcr p15, 0, r1, c7, c5, 6   // BPIALL
  dsb
  isb

  mrc p15, 0, r1, c1, c0, 0   // SCTLR
  bic r1, r1, #(1 << 1)       // A: no alignment checking
  orr r1, r1, #(1 << 0)       // M: enable the MMU
  orr r1, r1, #(1 << 11)      // Z: branch prediction
  orr r1, r1, #(1 << 12)      // I: instruction cache
  mcr p15, 0, r1, c1, c0, 0
  isb

  b _start
  .size draw_zynq_reset, . - draw_zynq_reset

// Reports an exception: r1 holds the address of its name.
  .type draw_zynq_fault, %function
draw_zynq_fault:
  mov r0, #SYS_WRITE0
  svc #0x123456
  ldr r1, =draw_zynq_fault_message
  mov r0, #SYS_WRITE0
  svc #0x123456
  mov r0, #SYS_EXIT
  ldr r1, =ADP_Stopped_RunTimeErrorUnknown
  svc #0x123456
  b .
  .size draw_zynq_fault, . - draw_zynq_fault

.macro draw_zynq_handler name
  ldr r1, =draw_zynq_\name\()_message
  b draw_zynq_fault
.endm

draw_zynq_undefined: draw_zynq_handler undefined
draw_zynq_svc: draw_zynq_handler svc
draw_zynq_prefetch: draw_zynq_handler prefetch
draw_zynq_data: draw_zynq_handler data
draw_zynq_irq: draw_zynq_handler irq
draw_zynq_fiq: draw_zynq_handler fiq
  .ltorg

  .section .text.draw_zynq_vectors, "ax", %progbits
  .balign 32
draw_zynq_vectors:
  b draw_zynq_reset
  b draw_zynq_undefined
  b draw_zynq_svc
  b draw_zynq_prefetch
  b draw_zynq_data
  b .
  b draw_zynq_irq
  b draw_zynq_fiq

  .section .rodata.draw_zynq_messages, "a", %progbits
draw_zynq_undefined_message: .asciz "\nUndefined instruction"
draw_zynq_svc_message: .asciz "\nUnexpected SVC"
draw_zynq_prefetch_message: .asciz "\nPrefetch abort"
draw_zynq_data_message: .asciz "\nData abort"
draw_zynq_irq_message: .asciz "\nUnexpected IRQ"
draw_zynq_fiq_message: .asciz "\nUnexpected FIQ"
draw_zynq_fault_message: .asciz " exception\n"

// The translation table. It is in .data, rather than .bss, because _start
// clears .bss after the MMU is enabled.
  .section .data.draw_zynq_ttb, "aw", %progbits
  .balign 16384
draw_zynq_ttb:
  .space 16384
