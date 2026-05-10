/*
 * trampoline.S — SATP-switching trap entry/exit for Sv39
 *
 * This code lives in the .trampoline section, which the linker script
 * places in its own page-aligned region. It is mapped at the TRAMPOLINE
 * virtual address in BOTH the kernel and every user page table, so it
 * is accessible before and after the SATP switch.
 *
 * Two entry points:
 *   uservec  — trap entry from U-mode (called via stvec)
 *   userret  — return to U-mode (called from C with two args)
 *
 * The trapframe is mapped at TRAPFRAME VA in the user page table
 * (without PTE_U, so user code can't access it). sscratch holds
 * the TRAPFRAME VA when in user mode.
 *
 * Register layout in struct sv39_trapframe:
 *   regs[0..31]   at offset 0..248   (x0-x31, x0 unused)
 *   kernel_satp   at offset 256
 *   kernel_sp     at offset 264
 *   usertrap_addr at offset 272
 *   sepc          at offset 280
 *
 * License: Apache 2.0
 */

#include <trapframe.h>

.section .trampoline
.globl uservec
.globl userret
.align 4

/*
 * uservec — trap entry from U-mode.
 *
 * On entry:
 *   sscratch = &cpupage (per-CPU structure, always)
 *   All GPRs contain user-mode values.
 *
 * sscratch points to cpupage; cpupage->trapframe (offset 40) holds
 * the trapframe VA. We swap a0 with sscratch to get cpupage, load
 * the trapframe pointer, then save all user registers.
 */
uservec:
    /* Swap a0 and sscratch: a0 = &cpupage, sscratch = user a0 */
    csrrw   a0, sscratch, a0

    /* Load trapframe pointer from cpupage->trapframe (offset 40) */
    ld      a0, 40(a0)

    /* Save all GPRs except a0 (saved below from sscratch) */
    sd      ra,  TF_RA(a0)
    sd      sp,  TF_SP(a0)
    sd      gp,  TF_GP(a0)
    sd      tp,  TF_TP(a0)
    sd      t0,  TF_T0(a0)
    sd      t1,  TF_T1(a0)
    sd      t2,  TF_T2(a0)
    sd      s0,  TF_S0(a0)
    sd      s1,  TF_S1(a0)
    /* a0 saved below */
    sd      a1,  TF_A1(a0)
    sd      a2,  TF_A2(a0)
    sd      a3,  TF_A3(a0)
    sd      a4,  TF_A4(a0)
    sd      a5,  TF_A5(a0)
    sd      a6,  TF_A6(a0)
    sd      a7,  TF_A7(a0)
    sd      s2,  TF_S2(a0)
    sd      s3,  TF_S3(a0)
    sd      s4,  TF_S4(a0)
    sd      s5,  TF_S5(a0)
    sd      s6,  TF_S6(a0)
    sd      s7,  TF_S7(a0)
    sd      s8,  TF_S8(a0)
    sd      s9,  TF_S9(a0)
    sd      s10, TF_S10(a0)
    sd      s11, TF_S11(a0)
    sd      t3,  TF_T3(a0)
    sd      t4,  TF_T4(a0)
    sd      t5,  TF_T5(a0)
    sd      t6,  TF_T6(a0)

    /*
     * Save user a0: sscratch currently holds user a0 (from the csrrw),
     * but we also need to restore sscratch = &cpupage. We stashed the
     * cpupage pointer in a0 before loading the trapframe, but a0 now
     * holds the trapframe. Recover cpupage: trapframe is at
     * cpupage->trapframe, so we can't easily go back. Instead, we
     * saved user a0 in sscratch and can restore cpupage from the
     * trapframe's kernel_satp vicinity. Simpler: re-derive cpupage.
     *
     * The trapframe has a cpupage field at TF_CPUPAGE (offset 288).
     * We store cpupage there during userret so uservec can recover it.
     */
    csrr    t0, sscratch        /* t0 = user a0 */
    sd      t0, TF_A0(a0)

    /* Save user PC */
    csrr    t0, sepc
    sd      t0, TF_SEPC(a0)

    /* Restore sscratch = &cpupage (saved in trapframe by userret) */
    ld      t0, TF_CPUPAGE(a0)
    csrw    sscratch, t0

    /*
     * Load kernel state from the trapframe BEFORE switching SATP.
     * After the SATP switch, a0 (TRAPFRAME VA) is only mapped in
     * the user page table, not the kernel's identity-mapped table.
     */
    ld      sp, TF_KERNEL_SP(a0)
    ld      t1, TF_USERTRAP(a0)

    /* Now switch to kernel address space */
    ld      t0, TF_KERNEL_SATP(a0)
    csrw    satp, t0
    sfence.vma  zero, zero

    /* Jump to usertrap() — sp and t1 were loaded before SATP switch */
    jr      t1

/*
 * userret — return to U-mode.
 *
 * Called from C: userret(TRAPFRAME_VA, user_satp)
 *   a0 = TRAPFRAME virtual address
 *   a1 = user's SATP value
 *
 * At this point we're running in kernel address space. We switch
 * to the user's address space, restore all GPRs from the trapframe,
 * and sret to user mode.
 */
userret:
    /* Switch to user address space */
    csrw    satp, a1
    sfence.vma  zero, zero

    /*
     * Store &cpupage in the trapframe so uservec can restore sscratch.
     * sscratch stays pointing to cpupage (not changed here).
     */
    csrr    a1, sscratch            /* a1 = &cpupage */
    sd      a1, TF_CPUPAGE(a0)     /* trapframe->cpupage = &cpupage */

    /* Restore all GPRs from trapframe */
    ld      ra,  TF_RA(a0)
    ld      sp,  TF_SP(a0)
    ld      gp,  TF_GP(a0)
    ld      tp,  TF_TP(a0)
    ld      t0,  TF_T0(a0)
    ld      t1,  TF_T1(a0)
    ld      t2,  TF_T2(a0)
    ld      s0,  TF_S0(a0)
    ld      s1,  TF_S1(a0)
    /* a0 restored last */
    ld      a1,  TF_A1(a0)
    ld      a2,  TF_A2(a0)
    ld      a3,  TF_A3(a0)
    ld      a4,  TF_A4(a0)
    ld      a5,  TF_A5(a0)
    ld      a6,  TF_A6(a0)
    ld      a7,  TF_A7(a0)
    ld      s2,  TF_S2(a0)
    ld      s3,  TF_S3(a0)
    ld      s4,  TF_S4(a0)
    ld      s5,  TF_S5(a0)
    ld      s6,  TF_S6(a0)
    ld      s7,  TF_S7(a0)
    ld      s8,  TF_S8(a0)
    ld      s9,  TF_S9(a0)
    ld      s10, TF_S10(a0)
    ld      s11, TF_S11(a0)
    ld      t3,  TF_T3(a0)
    ld      t4,  TF_T4(a0)
    ld      t5,  TF_T5(a0)
    ld      t6,  TF_T6(a0)

    /* Restore a0 last (it was our base pointer) */
    ld      a0,  TF_A0(a0)

    /* Return to user mode */
    sret
