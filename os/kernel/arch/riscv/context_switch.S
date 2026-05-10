/*
 * context_switch.S — RISC-V ring0 kernel call entry.
 *
 * __kercall_entry: saves ALL caller registers into a RISCV_CPU_REGISTERS
 *   frame on the per-CPU kernel stack, then tail-calls __kercall_dispatch.
 *   This is the RISC-V equivalent of x86 sysenter / MIPS syscall for
 *   the ring0 kernel call path (taskman/procnto S-mode threads).
 *
 * License: Apache 2.0
 */

#include <trap_asm.h>

/* Offset of tThread.reg within the tThread struct */
#define THREAD_REG_OFF  848

    .text
    .option norvc
    .globl __kercall_entry

/*
 * __kercall_entry — ring0 kernel call entry point for S-mode callers.
 *
 * Simulates a hardware trap: saves the caller's FULL register context
 * into a RISCV_CPU_REGISTERS frame on the per-CPU kernel stack, then
 * calls __kercall_dispatch(num, frame) in C.  The C function acquires
 * the kernel, copies frame → actives[cpu]->reg, dispatches
 * ker_call_table[num], and falls through to __ker_exit which restores
 * the thread via __ker_restore / sret.
 *
 * On entry (RISC-V calling convention):
 *   a0 = syscall number
 *   a1..a6 = syscall arguments (already packed by caller)
 *
 * "Returns" when __ker_exit eventually reschedules this thread:
 *   __ker_restore sets sepc = saved ra, sret jumps there.
 *   a0 = REGSTATUS (return value set by the kernel handler).
 */
__kercall_entry:
    /*
     * Step 1: save caller's sp, switch to per-CPU kernel stack.
     *
     * tp = kernel TLS in S-mode.  TLS.__reserved2[0] (offset 88)
     * holds the cpupage pointer.
     *
     * DO NOT use actives[cpu] here — another CPU's mark_running()
     * can change actives[this_cpu] at any time (without the kernel
     * lock), causing us to save into the wrong thread's reg.
     * Instead, save to the kernel stack; __kercall_dispatch copies
     * to actives[cpu]->reg after acquiring the kernel lock.
     */
    ld   t0, TLS_CPUPAGE(tp)               /* t0 = cpupage */
    sd   sp, CPUPAGE_SCRATCH_SP(t0)        /* save caller sp */
    ld   t1, CPUPAGE_CPU(t0)               /* t1 = cpu number */

    la   t2, ker_stack
    slli t3, t1, 3
    add  t2, t2, t3
    ld   sp, 0(t2)                          /* sp = ker_stack[cpu] */

    /*
     * Step 2: allocate a RISCV_CPU_REGISTERS frame on the kernel stack
     * and save ALL caller registers.
     */
    addi sp, sp, -FRAME_SIZE

    sd   ra,  REG_RA(sp)
    sd   ra,  REG_PC(sp)               /* saved PC = return address */
    /* Recover caller's sp from cpupage scratch */
    ld   t0, TLS_CPUPAGE(tp)
    ld   t0, CPUPAGE_SCRATCH_SP(t0)
    sd   t0,  REG_SP(sp)
    sd   gp,  REG_GP(sp)
    sd   tp,  REG_TP(sp)
    sd   zero, REG_T0(sp)              /* t0-t2 were scratch */
    sd   zero, REG_T1(sp)
    sd   zero, REG_T2(sp)
    sd   s0,  REG_S0(sp)
    sd   s1,  REG_S1(sp)
    sd   a0,  REG_A0(sp)               /* syscall number */
    sd   a1,  REG_A1(sp)
    sd   a2,  REG_A2(sp)
    sd   a3,  REG_A3(sp)
    sd   a4,  REG_A4(sp)
    sd   a5,  REG_A5(sp)
    sd   a6,  REG_A6(sp)
    sd   a7,  REG_A7(sp)
    sd   s2,  REG_S2(sp)
    sd   s3,  REG_S3(sp)
    sd   s4,  REG_S4(sp)
    sd   s5,  REG_S5(sp)
    sd   s6,  REG_S6(sp)
    sd   s7,  REG_S7(sp)
    sd   s8,  REG_S8(sp)
    sd   s9,  REG_S9(sp)
    sd   s10, REG_S10(sp)
    sd   s11, REG_S11(sp)
    sd   t3,  REG_T3(sp)
    sd   t4,  REG_T4(sp)
    sd   t5,  REG_T5(sp)
    sd   t6,  REG_T6(sp)

    /* Build sstatus: SPIE=1, SIE=0, SUM=1, preserve FS from CSR.
     * SPP is set to 1 (S-mode) for kernel threads.  For user-mode
     * threads (WAAA birth), __kercall_dispatch will fix SPP from
     * the thread's existing saved sstatus. */
    li   t2, (SSTATUS_SPP | SSTATUS_SPIE | SSTATUS_SUM)
    csrr t3, sstatus
    li   t4, SSTATUS_FS_MASK
    and  t3, t3, t4
    or   t2, t2, t3
    sd   t2, REG_SSTATUS(sp)

    /*
     * Step 3: call __kercall_dispatch(num, frame).
     * a0 still holds syscall number, a1 = pointer to saved regs.
     * The C function acquires the kernel lock, copies frame →
     * actives[cpu]->reg, dispatches, and tail-calls __ker_exit
     * (never returns here).
     */
    mv   a1, sp
    tail __kercall_dispatch
