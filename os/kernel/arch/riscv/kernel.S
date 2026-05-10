/*
 * RISC-V kernel entry/exit assembly.
 *
 * ker_start    — called once per CPU from kernel_init() to begin running
 *                the idle thread.
 * __ker_restore — restore full register context from RISCV_CPU_REGISTERS
 *                 and return to thread via sret.
 *
 * Reference: arch/x86_64/kernel.S
 *
 * License: Apache 2.0
 */

#include <trap_asm.h>

    .text
    .option norvc           /* no compressed instructions in kernel asm */

    .globl ker_start
    .globl __ker_restore

/*
 * ker_start — start execution of the first thread on this CPU.
 *
 * Called from kernel_init() after all initialization is done.
 * tp already holds &cpupage (set by kmain/kernel_init).
 * Switches to the kernel stack and jumps to __ker_exit (C function),
 * which restores actives[cpu]->reg and srets to the idle thread.
 *
 * The boot CPU (any hart) enters here once after kernel_init().
 */
ker_start:
    /* Switch to this CPU's kernel stack: ker_stack[get_cpunum()]
     * tp = TLS in S-mode; TLS.__reserved2[0] (offset 88) = cpupage */
    ld   t0, TLS_CPUPAGE(tp)    /* t0 = cpupage */
    ld   t1, CPUPAGE_CPU(t0)    /* t1 = cpunum */
    slli t1, t1, 3              /* t1 = cpunum * 8 */
    la   t0, ker_stack
    add  t0, t0, t1             /* t0 = &ker_stack[cpunum] */
    ld   sp, 0(t0)

    /* Ensure sscratch = 0 (S-mode convention) */
    csrw sscratch, zero

    /* Jump to __ker_exit (C function, never returns) */
    tail __ker_exit


/*
 * __ker_restore — restore all GPRs from a RISCV_CPU_REGISTERS struct
 *                 and return to the thread via sret.
 *
 * Called from __ker_exit() as the final step of leaving the kernel.
 * Also used as the return path from U-mode trap handlers (tail call).
 * This function never returns.
 *
 * Arguments:
 *   a0 = pointer to RISCV_CPU_REGISTERS (in kernel memory):
 *         gpr[0..31] at offsets REG_ZERO..REG_T6
 *         pc         at offset REG_PC
 *         sstatus    at offset REG_SSTATUS
 *
 * sscratch protocol:
 *   If returning to U-mode (SPP=0): set sscratch = a0 (&thp->reg)
 *   If returning to S-mode (SPP=1): leave sscratch = 0
 */
__ker_restore:
    /*
     * Disable interrupts FIRST — before loading from the save area.
     * A timer interrupt during register restoration could corrupt
     * state if a nested __ker_exit changes actives[].
     */
    li   t0, SSTATUS_SIE
    csrc sstatus, t0

    /* Validate that a0 points to kernel space */
    li   t0, 0xffffffc000000000
    bgeu a0, t0, 1f
    /* a0 is not a kernel pointer — crash */
    li   t0, SSTATUS_SIE
    csrs sstatus, t0                    /* re-enable for kprintf */
    call __ker_restore_bad_ptr
1:
    /* Load saved PC into sepc — catch NULL before sret */
    ld   t0, REG_PC(a0)
    bnez t0, 2f
    /* PC is NULL — crash with diagnostic */
    li   t0, SSTATUS_SIE
    csrs sstatus, t0                    /* re-enable for kprintf */
    call __ker_restore_null_pc
2:
    csrw sepc, t0

    /*
     * Load saved sstatus.  Check SPP to decide sscratch:
     *   SPP=0 (U-mode return): set sscratch = a0 (&thp->reg)
     *   SPP=1 (S-mode return): sscratch stays 0
     */
    ld   t0, REG_SSTATUS(a0)
    csrw sstatus, t0
    andi t1, t0, SSTATUS_SPP
    bnez t1, 3f
    /* U-mode return — arm sscratch for next trap entry */
    csrw sscratch, a0
3:
    /*
     * Restore all GPRs except x0 (zero) and x10 (a0).
     * a0 is restored last since it's the base pointer.
     */
    ld   x1,  REG_RA(a0)               /* ra  */
    ld   x2,  REG_SP(a0)               /* sp  */
    ld   x3,  REG_GP(a0)               /* gp  */
    ld   x4,  REG_TP(a0)               /* tp  */
    ld   x5,  REG_T0(a0)               /* t0  */
    ld   x6,  REG_T1(a0)               /* t1  */
    ld   x7,  REG_T2(a0)               /* t2  */
    ld   x8,  REG_S0(a0)               /* s0  */
    ld   x9,  REG_S1(a0)               /* s1  */
    /* x10 (a0) skipped — restored last below */
    ld   x11, REG_A1(a0)               /* a1  */
    ld   x12, REG_A2(a0)               /* a2  */
    ld   x13, REG_A3(a0)               /* a3  */
    ld   x14, REG_A4(a0)               /* a4  */
    ld   x15, REG_A5(a0)               /* a5  */
    ld   x16, REG_A6(a0)               /* a6  */
    ld   x17, REG_A7(a0)               /* a7  */
    ld   x18, REG_S2(a0)               /* s2  */
    ld   x19, REG_S3(a0)               /* s3  */
    ld   x20, REG_S4(a0)               /* s4  */
    ld   x21, REG_S5(a0)               /* s5  */
    ld   x22, REG_S6(a0)               /* s6  */
    ld   x23, REG_S7(a0)               /* s7  */
    ld   x24, REG_S8(a0)               /* s8  */
    ld   x25, REG_S9(a0)               /* s9  */
    ld   x26, REG_S10(a0)              /* s10 */
    ld   x27, REG_S11(a0)              /* s11 */
    ld   x28, REG_T3(a0)               /* t3  */
    ld   x29, REG_T4(a0)               /* t4  */
    ld   x30, REG_T5(a0)               /* t5  */
    ld   x31, REG_T6(a0)               /* t6  */

    /* Restore a0 last — a0 still holds the struct base address */
    ld   a0, REG_A0(a0)

    sret
