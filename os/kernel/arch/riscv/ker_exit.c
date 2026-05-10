/*
 * RISC-V __ker_exit — exit kernel and restore active thread's context.
 *
 * Called from:
 *   - ker_start (assembly) on boot to begin the idle thread
 *   - cpu_idle() (via idle_pick_thread) to dispatch a thread
 *   - __kercall_dispatch() when a kernel call causes a reschedule
 *   - Fault handlers (nano_signal.c, nano_xfer.c, nano_thread.c)
 *     when they need to resume a thread after setting up its register context
 *
 * SMP protocol:
 *   __ker_exit is always entered with the kernel held (INKERNEL_NOW set
 *   for this CPU) — either from __kercall/__Ring0_r (which acquired it),
 *   or from cpu_idle (which acquired it in idle_pick_thread).
 *
 *   The kernel is released (via release_kernel) just before restoring the
 *   thread's register context.  This matches the original QNX design:
 *   the kernel is held for the entire entry-handler-exit sequence.
 *
 * Reference: openqnx/trunk/services/system/ker/mips/kernel.S __ker_exit_start
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "externs.h"
#include <cpu_inline.h>
#include <sys/storage.h>
#include <sbi.h>

/* Called from __ker_restore (kernel.S) when a0 is not a kernel pointer */
void __ker_restore_bad_ptr(CPU_REGISTERS *regs)
{
    kprintf("FATAL: __ker_restore bad ptr! a0=%p (expected kernel address)\n",
            (void *)regs);
    kprintf("  ra=%lx sp=%lx\n",
            (unsigned long)__builtin_return_address(0),
            (unsigned long)__builtin_frame_address(0));
    crash();
}

/* Called from __ker_restore (kernel.S) when saved PC is NULL */
void __ker_restore_null_pc(CPU_REGISTERS *regs)
{
    unsigned cpu = get_cpunum();
    tThread *thp = get_active_thread(cpu);
    kprintf("FATAL: __ker_restore PC=0! cpu=%u thp=%p\n",
            cpu, (void *)thp);
    if (thp) {
        kprintf("  tid=%u pid=%d state=%u flags=0x%x syscall=%d\n",
                thp->tid,
                thp->process ? (int)thp->process->pid : -1,
                thp->state, thp->flags, thp->syscall);
        kprintf("  reg.ra=%lx reg.sp=%lx reg.pc=%lx reg.sstatus=%lx\n",
                (unsigned long)regs->gpr[RISCV_REG_RA],
                (unsigned long)regs->gpr[RISCV_REG_SP],
                (unsigned long)regs->pc,
                (unsigned long)regs->sstatus);
        kprintf("  reg.a0=%lx reg.a7=%lx\n",
                (unsigned long)regs->gpr[RISCV_REG_A0],
                (unsigned long)regs->gpr[RISCV_REG_A7]);
    }
    crash();
}

/*
 * SMP support variables.
 * cpunum is kept for APS/module compat; not used by kernel proper.
 * num_processors is set in syspage_init().
 */
#if CONFIG_PROCESSORS_MAX > 1
uint8_t cpunum;
unsigned num_processors;
#endif

/*
 * __ker_restore — assembly function in kernel.S
 * Restores all GPRs from CPU_REGISTERS and srets to the thread.
 * Never returns.
 */
extern void __attribute__((noreturn)) __ker_restore(CPU_REGISTERS *regs);

/*
 * __ker_exit — exit the kernel and resume the active thread.
 *
 * The kernel is held on entry (INKERNEL_NOW set).
 *
 * Sequence:
 *   1. Set inkernel flags to NOW | EXIT | LOCK
 *   2. Drain pending interrupt events
 *   3. Handle address space switch
 *   4. Handle process switch (PLS update)
 *   5. Handle special return processing (specret / WAAA)
 *   6. Disable interrupts, re-check intrevent_pending
 *   7. Handle async thread flags (timeslice/resched)
 *   8. Release kernel (clear flags byte + fence)
 *   9. Set TLS pointers
 *  10. Restore registers via __ker_restore (never returns)
 */
void __attribute__((noreturn)) __ker_exit(void)
{
    tThread *thp;
    unsigned aflags;
    unsigned loop_count = 0;

    for (;;) {
        unsigned cpu = get_cpunum();
        thp = get_active_thread(cpu);
        if (thp == NULL) {
            /*
             * No runnable thread (block() cleared actives[cpu]).
             * Release the kernel and re-enter cpu_idle which will
             * pick a thread from the dispatch queue.  Reset the
             * stack to the per-CPU kernel stack top to prevent
             * stack growth from repeated __ker_exit → cpu_idle
             * transitions.
             *
             * Switch tp to the per-CPU idle thread TLS before
             * jumping.  The last __ker_restore loaded tp with
             * the dispatched thread's TLS; that thread can now
             * be dispatched on another CPU, making its TLS shared
             * and the cpupage pointer at offset 88 a race target.
             * idle_tls[cpu] is private to this CPU — no other CPU
             * will ever write to it.
             */
            idle_tls[cpu]->__reserved2[0] = cpupageptr[cpu];
            __asm__ volatile("mv tp, %0" :: "r"(idle_tls[cpu]));
            release_kernel();
            __asm__ volatile(
                "slli t0, %0, 3\n"
                "la   t1, ker_stack\n"
                "add  t1, t1, t0\n"
                "ld   sp, 0(t1)\n"    /* sp = ker_stack[cpu] */
                "mv   a0, %0\n"
                "tail cpu_idle\n"
                :: "r"((unsigned long)cpu) : "memory");
            __builtin_unreachable();
        }

        if (++loop_count > 100) {
            kprintf("__ker_exit STUCK: cpu=%u thp=%p tid=%u state=%u ie=%u af=%x\n",
                    cpu, (void *)thp,
                    thp ? thp->tid : ~0U,
                    thp ? thp->state : 99,
                    intrevent_pending,
                    thp ? thp->async_flags : 0);
            loop_count = 0;
        }

        /*
         * If no thread is active (block() found nothing runnable),
         * release the kernel and return to the cpu_idle loop.
         */
        if (!thp) {
            release_kernel();
            cpu_idle(cpu);
            __builtin_unreachable();
        }



        /*
         * Set flags byte only — preserves the CPU owner in byte 3
         * that was set by acquire_kernel.  Using set_inkernel() here
         * would overwrite all 4 bytes and destroy the CPU number,
         * allowing other CPUs to enter the kernel simultaneously.
         * Matches MIPS: NEW_INKERNEL_BITS(t3, NOW|LOCK|EXIT)
         */
        set_inkernel_flags(INKERNEL_NOW | INKERNEL_EXIT | INKERNEL_LOCK);

        InterruptEnable();

        /* Drain pending interrupt events.  A drained SIGEV_INTR can
         * ready a higher-priority thread and call mark_running() which
         * updates actives[cpu].  If that happens, our local 'thp' is
         * now stale — restart the loop so we dispatch the new active. */
        if (intrevent_pending) {
            intrevent_drain();
            if (get_active_thread(get_cpunum()) != thp)
                continue;
        }

        /* Address space switch */
        if (thp->aspace_prp && aspaces_prp[get_cpunum()] != thp->aspace_prp)
            memmgr.aspace(thp->aspace_prp, &aspaces_prp[get_cpunum()]);

        /* Process switch — update actives_prp and PLS */
        if (actives_prp[get_cpunum()] != thp->process) {
            actives_prp[get_cpunum()] = thp->process;
            if (cpupageptr[get_cpunum()])
                cpupageptr[get_cpunum()]->pls = thp->process->pls;
        }

        /* Special return processing (signal delivery, WAAA, etc.) */
        if (thp->flags & QRV_FLG_THR_SPECRET_MASK) {
            specialret(thp);
            continue;
        }

        InterruptDisable();

        /* Re-check after disabling interrupts */
        if (intrevent_pending)
            continue;

        /* Atomically read and clear async flags */
        aflags = __sync_lock_test_and_set(&thp->async_flags, 0);
        if (aflags) {
            InterruptEnable();
            if (aflags & (QRV_ATF_TIMESLICE | QRV_ATF_SMP_RESCHED)) {
                tThread *old_act = thp;
                resched();
                /* Only loop if actives[] actually changed — otherwise
                   the timer tick just re-arms the same flag endlessly */
                if (get_active_thread(cpu) != old_act)
                    continue;
            }
            /* Other async flags (not timeslice): always recheck */
            if (aflags & ~(unsigned)(QRV_ATF_TIMESLICE | QRV_ATF_SMP_RESCHED))
                continue;
        }

        break;
    }

    /* Set TLS on cpupage for user-visible access */
    if (cpupageptr[get_cpunum()])
        cpupageptr[get_cpunum()]->tls = thp->un.lcl.tls;

    /*
     * Set tp in the saved register context.
     * __ker_restore will load this into the hardware tp on sret.
     *
     * For S-mode threads: tp must be a kernel address so that
     * get_cpunum() works.  Loader threads call ThreadTLS during
     * spawn, which sets un.lcl.tls to a user address while the
     * thread is still in S-mode.  Use idle_tls[cpu] in that case.
     *
     * For U-mode threads: tp = user TLS (thp->un.lcl.tls).
     */
    if ((thp->reg.sstatus & SSTATUS_SPP) &&
        (uint64_t)thp->un.lcl.tls < 0xffffffc000000000UL) {
        unsigned cpu = get_cpunum();
        idle_tls[cpu]->__reserved2[0] = cpupageptr[cpu];
        thp->reg.gpr[RISCV_REG_TP] = (uint64_t)idle_tls[cpu];
    } else {
        thp->reg.gpr[RISCV_REG_TP] = (uint64_t)thp->un.lcl.tls;
    }

    /*
     * Populate trap_aux fields for the next U-mode trap entry.
     * When this thread traps back from U-mode, sscratch holds
     * &thp->reg, and trap.S reads kernel_sp/kernel_tp at fixed
     * offsets past the register save area.
     *
     * kernel_tp = kernel TLS (so tp = TLS in S-mode, compatible
     * with libc's LIBC_TLS()).
     *
     * Also store cpupage pointer in TLS.__reserved2[0] so that
     * get_cpunum() can reach it via tp → TLS → cpupage → cpu.
     */
    {
        unsigned cpu = get_cpunum();
        chk_kernel_sp((uintptr_t)ker_stack[cpu], "ker_exit:trap_aux.kernel_sp");
        thp->trap_aux.kernel_sp = (uint64_t)ker_stack[cpu];

        if (thp->reg.sstatus & SSTATUS_SPP) {
            /*
             * S-mode thread (kernel/taskman): tp will be loaded from
             * thp->reg.gpr[TP] = thp->un.lcl.tls by __ker_restore.
             * Ensure that TLS has cpupage at __reserved2[0] so
             * get_cpunum() works when this thread runs.
             */
            thp->un.lcl.tls->__reserved2[0] = cpupageptr[cpu];
        } else {
            /*
             * U-mode thread: on trap re-entry, trap.S loads
             * kernel_tp into tp.  Use the per-CPU idle TLS —
             * it is private to this CPU and its cpupage pointer
             * at __reserved2[0] will never be overwritten by
             * a thread migrating to another CPU.
             */
            idle_tls[cpu]->__reserved2[0] = cpupageptr[cpu];
            thp->trap_aux.kernel_tp = (uint64_t)idle_tls[cpu];
        }
    }

    /*
     * Release kernel — clears INKERNEL_NOW (and all other flags in
     * byte 1) with a single byte store + fence.  Other CPUs spinning
     * in acquire_kernel() will see INKERNEL_NOW go to 0 and can proceed.
     */
    release_kernel();

    /* Check: S-mode thread must not have user-space tp */
    if ((thp->reg.sstatus & SSTATUS_SPP) &&
        thp->reg.gpr[RISCV_REG_TP] < 0xffffffc000000000UL) {
        kprintf("FATAL: __ker_exit dispatching S-mode thread with "
                "user tp=%lx pid=%d tid=%d tls=%p\n",
                (unsigned long)thp->reg.gpr[RISCV_REG_TP],
                thp->process->pid, thp->tid,
                (void *)thp->un.lcl.tls);
        crash();
    }

    /* Restore all registers and sret to the thread — never returns.
     * __ker_restore sets sscratch = &thp->reg if returning to U-mode. */
    __ker_restore(&thp->reg);
}
