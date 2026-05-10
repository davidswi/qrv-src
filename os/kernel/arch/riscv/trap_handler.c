/*
 * RISC-V S-mode trap handler (C part).
 *
 * strap_handler_c is called from trap.S for all S-mode traps:
 * interrupts (timer, PLIC, IPI), ecalls, and exceptions.
 *
 * The argument is a pointer to a CPU_REGISTERS frame on the kernel
 * stack — same layout as tThread.reg.  For ecalls that reschedule,
 * the frame is copied to act->reg and __ker_exit restores from there.
 * For interrupts and error returns, the assembly return path restores
 * directly from the frame.
 *
 * License: Apache 2.0
 */

#include "externs.h"
#include <cpu_inline.h>
#include <sbi.h>
#include <arch/fault.h>

/*
 * Cause names for the most common S-mode exceptions.
 */
static const char *scause_name(uint64_t cause)
{
    switch (cause) {
    case RISCV_EXC_INSN_MISALIGNED:    return "instruction address misaligned";
    case RISCV_EXC_INSN_ACCESS_FAULT:  return "instruction access fault";
    case RISCV_EXC_ILLEGAL_INSN:       return "illegal instruction";
    case RISCV_EXC_BREAKPOINT:         return "breakpoint";
    case RISCV_EXC_LOAD_MISALIGNED:    return "load address misaligned";
    case RISCV_EXC_LOAD_ACCESS_FAULT:  return "load access fault";
    case RISCV_EXC_STORE_MISALIGNED:   return "store address misaligned";
    case RISCV_EXC_STORE_ACCESS_FAULT: return "store access fault";
    case RISCV_EXC_ECALL_U:            return "ecall from U-mode";
    case RISCV_EXC_ECALL_S:            return "ecall from S-mode";
    case RISCV_EXC_INSN_PAGE_FAULT:    return "instruction page fault";
    case RISCV_EXC_LOAD_PAGE_FAULT:    return "load page fault";
    case RISCV_EXC_STORE_PAGE_FAULT:   return "store page fault";
    default:                           return "unknown";
    }
}

/*
 * IPI handler — process inter-processor interrupt commands.
 * Called from strap_handler_c on scause=1 (supervisor software interrupt).
 *
 * Ordering: clear SSIP BEFORE reading ipicmds to avoid lost-wakeup race.
 */
static void ipi_handler(void)
{
    unsigned cpu = get_cpunum();

    /* Clear SSIP before reading ipicmds — prevents lost-wakeup race */
    w_sip(r_sip() & ~SIP_SSIP);

    /* Atomically swap out all pending commands */
    uint32_t cmds = __sync_lock_test_and_set(&ipicmds[cpu], 0);
    if (cmds == 0)
        return;

    if (cmds & IPI_TLB_FLUSH)
        __asm__ volatile("sfence.vma" ::: "memory");

    if ((cmds & IPI_CLOCK_LOAD) && !kopt.disable_timer)
        sbi_set_timer(r_time() + qtimeptr->timer_load);

    if (cmds & IPI_PARKIT)
        for (;;) __asm__ volatile("wfi");

    if (cmds & IPI_TLB_SAFE) {
        extern void set_safe_aspace(unsigned cpu);
        set_safe_aspace(cpu);
    }

    /*
     * IPI_RESCHED, IPI_TIMESLICE, IPI_CHECK_INTR:
     * The wfi wakeup itself is sufficient — the CPU re-evaluates
     * scheduling state after sret returns to the idle loop.
     *
     * IPI_CONTEXT_SAVE, IPI_INTR_MASK/UNMASK:
     * NYI — log if hit unexpectedly.
     */
}

/*
 * smode_preempt — called when a timer interrupt sets async_flags on
 * the active S-mode thread.  The full register context is now saved
 * in the trap frame (all 31 GPRs).  We copy it to act->reg, acquire
 * the kernel, and enter __ker_exit which will check the flags, call
 * resched(), and dispatch the next thread.
 */
void __attribute__((noreturn)) smode_preempt(void)
{
    acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);
    __ker_exit();
}

void
strap_handler_c(CPU_REGISTERS *regs)
{
    uint64_t scause = r_scause();

    if (scause & (1UL << 63)) {
        /* Interrupt — increment nesting depth (byte 0 of inkernel).
         * Matches MIPS ADJUST_INKERNEL(k0,k1,k1,1,1) at interrupt entry.
         * This tells intrevent_add and other code that we're in interrupt
         * context, preventing unsafe fast-path event delivery. */
        atomic_add(&inkernel, 1);

        register unsigned long sp_at_entry __asm__("sp");
        unsigned long saved_sp = sp_at_entry;

        unsigned long cause = scause & ~(1UL << 63);

        if (cause == RISCV_INT_STIMER) {
            /*
             * Supervisor timer interrupt.
             *
             * If this CPU holds the kernel, just rearm the timer and
             * return — don't call ANY C handler code.  Even calling
             * clock_handler (which returns NULL immediately) uses
             * caller-saved registers as scratch, and the C compiler's
             * address computations for BSS globals (actives_fpu,
             * ker_stack, etc.) are somehow leaking into user thread
             * register save areas.
             *
             * When the kernel is NOT active, call clock_handler
             * normally — it only touches this CPU's thread (per-CPU
             * model, no cross-CPU access).
             */
            if (am_inkernel()) {
                /* Minimal path: just rearm the timer */
                if (!kopt.disable_timer)
                    sbi_set_timer(r_time() + qtimeptr->timer_load);
            } else {
                tIntrLevel *ilp = &interrupt_level[0];
                tInterrupt *itp = ilp->queue;
                while (itp) {
                    itp->fire_count++;
                    if (itp->handler) {
                        const struct sigevent *ev = itp->handler(itp->area, itp->id);
                        if (ev)
                            intrevent_add(ev, itp->thread, itp);
                    }
                    itp = itp->next;
                }
            }
        } else if (cause == RISCV_INT_SEXT) {
            /* Supervisor external interrupt (PLIC) */
            extern int plic_claim(void);
            extern void plic_complete(int irq);
            extern void plic_record_claim(int irq);
            int irq = plic_claim();
            if (irq > 0) {
                /* Convert PLIC IRQ to internal interrupt level using
                 * the same mapping as InterruptAttach/Unmask.
                 * The PLIC vector = PLIC_VECTOR_BASE + irq. */
                int level = get_interrupt_level(NULL,
                                (unsigned)(irq + 32));
                if (level < 0) {
                    plic_complete(irq);
                } else {
                tIntrLevel *ilp = &interrupt_level[level];
                tInterrupt *itp = ilp->queue;
                int has_kernel_handler = 0;
                while (itp) {
                    itp->fire_count++;
                    if (itp->handler) {
                        has_kernel_handler = 1;
                        const struct sigevent *ev = itp->handler(itp->area, itp->id);
                        if (ev)
                            intrevent_add(ev, itp->thread, itp);
                    } else if (itp->thread) {
                        /* IST model: queue a SIGEV_INTR event via the
                         * kernel's intrevent queue.  The trap handler
                         * does NOT hold the kernel lock, so we cannot
                         * safely call ready() from here — it would race
                         * with dispatch-queue manipulation.  Deferring
                         * to intrevent_drain (called from __ker_exit /
                         * cpu_idle under the kernel lock) gives us the
                         * right semantics: ready() if STATE_INTR, else
                         * set QRV_FLG_THR_INTR_PENDING so the next
                         * InterruptWait returns immediately.
                         * See openqnx services/system/ker/mips/
                         * interrupt.c:117-119 for the original pattern. */
                        struct sigevent ev;
                        SIGEV_INTR_INIT(&ev);
                        intrevent_add(&ev, AP_INTREVENT_FROM_IO(itp->thread), itp);
                    }
                    itp = itp->next;
                }
                /* Auto-mask at PLIC level (priority=0) until the owner
                 * raises the level back via InterruptUnmask. */
                interrupt_mask((unsigned)level, NULL);
                /*
                 * Complete strategy depends on who handled the claim:
                 *   kernel handler — ran synchronously in this trap,
                 *     so the source is quiescent now; complete here.
                 *   IST (no kernel handler) — the drain happens later
                 *     in the ist_thread; defer the complete to the
                 *     InterruptUnmask path so the gateway transitions
                 *     InService→Idle (not Pending), which would
                 *     otherwise produce one spurious IRQ per real one.
                 */
                if (has_kernel_handler)
                    plic_complete(irq);
                else
                    plic_record_claim(irq);
                } /* else (level >= 0) */
            }
        } else if (cause == RISCV_INT_SSW) {
            /* Supervisor software interrupt (IPI) */
            ipi_handler();
        }
        /*
         * Note: interrupt handlers (especially PLIC IST wakeup via
         * ready()) can legitimately change actives[cpu].  This is
         * normal QNX behavior — the scheduler decides whether the
         * woken thread should preempt the current one.  __ker_exit
         * will handle the dispatch on return from the interrupt.
         *
         * Only check sp — a corrupted sp would indicate a real bug.
         */
        {
            register unsigned long sp_now __asm__("sp");
            if (sp_now != saved_sp) {
                kprintf("INTR BUG: sp changed! cause=%lu "
                        "sp_entry=%lx sp_now=%lx\n",
                        cause, saved_sp, sp_now);
                crash();
            }
        }

        /* Decrement interrupt nesting depth (matches increment above).
         * Matches MIPS ADJUST_INKERNEL(k0,k1,k1,-1,0) at interrupt exit. */
        atomic_sub(&inkernel, 1);

        /*
         * If the interrupt queued an event (e.g. SIGEV_INTR for an IST)
         * AND we're returning to U-mode (SPP=0), route through
         * __ker_exit so the event is drained and the readied thread
         * gets a chance to run.  Without this, the event can sit in
         * the pending queue indefinitely: trap.S's return path goes
         * straight to __ker_restore, and the fast path in
         * __kercall_dispatch already skips drain when the caller's
         * state is unchanged.
         *
         * If SPP=1 (interrupt from S-mode kernel code) we cannot safely
         * acquire the kernel here — the interrupted code may already
         * hold it.  In that case the event is handled at the next
         * __ker_exit by whoever is running kernel code.
         */
        if (intrevent_pending && !(regs->sstatus & SSTATUS_SPP)) {
            acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);
            __ker_exit();
            /* never returns */
        }
        return;
    }

    /* ecall from U-mode (8) or S-mode (9) — dispatch kernel call.
     * S-mode ecalls happen when cpu_force_thread_destroyall() sets
     * a taskman thread's PC to kercallptr (ecall instruction in syspage). */
    if (scause == RISCV_EXC_ECALL_S)
        sbi_ecall_console_putc('9');
    if (RISCV_EXC_IS_ECALL(scause)) {
        unsigned num = (unsigned)regs->gpr[RISCV_REG_A7];
        int from_smode = (scause == RISCV_EXC_ECALL_S);

        /*
         * Pack arguments from the trap frame (read-only: copies
         * register values into a local kargs before we touch the
         * kernel).
         */
        union kerargs kargs;
        memset(&kargs, 0, sizeof(kargs));
        uint64_t *kap = (uint64_t *)&kargs;
        kap[0] = regs->gpr[RISCV_REG_A0];
        kap[1] = regs->gpr[RISCV_REG_A1];
        kap[2] = regs->gpr[RISCV_REG_A2];
        kap[3] = regs->gpr[RISCV_REG_A3];
        kap[4] = regs->gpr[RISCV_REG_A4];
        kap[5] = regs->gpr[RISCV_REG_A5];

#ifdef CONFIG_TRACE_SYSCALLS
        if (num != __KER_DBGPRINT) {
            static const char * const _knames[] = {
                [0]  = "nop",         [1]  = "trace_event",
                [2]  = "ring0",       [3]  = "dbgprint",
                [7]  = "cpupage_get", [8]  = "cpupage_set",
                [10] = "msg_current", [11] = "msg_sendv",
                [12] = "msg_sendvnc", [13] = "msg_error",
                [14] = "msg_recv",    [15] = "msg_replyv",
                [16] = "msg_readv",   [17] = "msg_writev",
                [18] = "msg_rdwr",    [19] = "msg_info",
                [20] = "send_pulse",  [21] = "deliver_ev",
                [22] = "msg_keydata", [23] = "msg_readiov",
                [24] = "msg_rcvpulse",[25] = "msg_verify_ev",
                [35] = "ch_create",   [36] = "ch_destroy",
                [39] = "con_attach",  [40] = "con_detach",
                [41] = "con_srvinfo", [42] = "con_cliinfo",
                [43] = "con_flags",
                [46] = "thr_create",  [47] = "thr_destroy",
                [48] = "thr_destroyall",
                [49] = "thr_detach",  [50] = "thr_join",
                [52] = "thr_ctl",
                [65] = "clock_time",  [67] = "clock_period",
                [70] = "timer_cre",   [71] = "timer_del",
                [72] = "timer_set",   [75] = "timer_timeout",
                [78] = "sync_create", [79] = "sync_destroy",
                [80] = "mtx_lock",    [81] = "mtx_unlock",
                [82] = "cv_wait",     [83] = "cv_signal",
                [84] = "sem_post",    [85] = "sem_wait",
                [88] = "sched_get",   [89] = "sched_set",
                [90] = "sched_yield",
            };
            const char *_nm = (num < sizeof(_knames)/sizeof(_knames[0]) && _knames[num])
                               ? _knames[num] : "?";
            kprintf("ecall: %-14s(%3u) a0=%lx a1=%lx a2=%lx\n",
                    _nm, num,
                    regs->gpr[RISCV_REG_A0],
                    regs->gpr[RISCV_REG_A1],
                    regs->gpr[RISCV_REG_A2]);
        }
#endif

        acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);
        tThread *act = get_active_thread(get_cpunum());

        if (!act || !act->process) {
            kprintf("FATAL: ecall on cpu %u with act=%p process=%p\n",
                    get_cpunum(), (void *)act,
                    act ? (void *)act->process : NULL);
            crash();
        }

        if (from_smode) {
            /*
             * S-mode ecall: regs is a stack frame, not &act->reg.
             * Copy to act->reg and fix up sstatus for S-mode return.
             * Must preserve SUM so kercall handlers can touch user
             * memory, and preserve FS so FPU state isn't lost.
             */
            act->reg = *regs;
            act->reg.sstatus = SSTATUS_SPP | SSTATUS_SPIE | SSTATUS_SUM |
                               (regs->sstatus & SSTATUS_FS);
        }
        /*
         * U-mode ecall: regs IS &act->reg — trap.S saved directly
         * into the thread's register area.  No copy needed.
         *
         * Advance past the ecall instruction (4 bytes) now that we
         * hold the kernel lock: no other CPU can be concurrently
         * touching act->reg, so the read-modify-write is safe.
         * Operate on act->reg (not `regs`): for U-mode they alias,
         * for S-mode the frame copy we just did makes act->reg the
         * definitive store going forward.
         */
        act->reg.pc += 4;

        /*
         * Reject invalid syscall numbers AFTER advancing the PC so
         * the faulting thread resumes past the ecall instead of
         * re-triggering it in an infinite loop.
         */
        if (num >= __KER_BAD) {
            kprintf("ecall: invalid syscall %u from sepc=%lx\n",
                    num, (unsigned long)(act->reg.pc - 4));
            act->reg.gpr[RISCV_REG_A0] = (uint64_t)(-1L);
            release_kernel();
            return;
        }

        act->syscall = (int32_t)num;
        SETREGSTATUS(&act->reg, 0);
        REGTYPE(&act->reg) = num;

        /*
         * Clear per-call state that must not leak across syscalls.
         * Mirrors __kercall_dispatch in kercalls.c.  A persistent
         * QRV_FLG_THR_KERERR_SET causes paths like ker_sync_condvar_wait
         * to abort without blocking — producing a tight user-space
         * cond_wait loop that never yields to the IST (see v0.22
         * ls-on-fs-qrv hang).
         */
        act->flags &= ~(QRV_FLG_THR_KERERR_SET | QRV_FLG_THR_BUFF_MSG);

        int ret = ker_call_table[num](act, &kargs);

        if (ret == ENOERROR) {
            __ker_exit();
            /* NOTREACHED */
        }

        if (act->state != STATE_RUNNING ||
            get_active_thread(get_cpunum()) != act) {
            __ker_exit();
            /* NOTREACHED */
        }

        /* Error return — release kernel, write negated errno to
         * act->reg (same as regs for U-mode, different for S-mode).
         * For U-mode: regs == &act->reg, so writing regs works.
         * For S-mode: we already copied to act->reg above, but the
         * caller's stack frame also needs the return value. */
        release_kernel();
        regs->gpr[RISCV_REG_A0] = (uint64_t)(-(long)ret);

        return;
    }

    /*
     * Page faults (scause 12/13/15): if an xfer fault handler is
     * installed for this CPU, invoke it — this is the recovery path
     * for xfer_memcpy and friends when they touch unmapped user pages.
     *
     * Hardening: only dispatch to the xfer handler if the faulting
     * address (stval) is in user space.  A fault on a kernel address
     * while an xfer handler is active indicates a real kernel bug —
     * fall through to the crash dump instead of silently longjmp'ing.
     */
    if (RISCV_EXC_IS_PAGE_FAULT(scause)) {
        unsigned cpu = get_cpunum();
        const struct fault_handlers *fh = xfer_handlers[cpu];
        if (fh && fh->fault) {
            uint64_t fault_addr = r_stval();
            if (fault_addr < KERNEL_VIRT_BASE) {
                /* User-space fault during xfer — expected, recover */
                tThread *act = get_active_thread(cpu);
                unsigned flags = RISCV_EXC_IS_STORE(scause) ? SIGCODE_STORE : 0;
                fh->fault(act, &act->reg, flags);
                /* fault handler does longjmp — should not return */
            }
            /* Kernel-address fault during xfer — fall through to crash */
            kprintf("XFER BUG: page fault at kernel VA %lx during xfer "
                    "(sepc=%lx scause=%lu)\n",
                    (unsigned long)fault_addr,
                    (unsigned long)r_sepc(), scause);
        }
    }

    /*
     * U-mode fault: the user program did something illegal.
     * Call usr_fault to record the fault info and mark the thread
     * for destruction, then enter __ker_exit which will destroy it
     * and eventually notify the parent via process_threads_destroyed.
     */
    if (!(regs->sstatus & SSTATUS_SPP)) {
        tThread *act = get_active_thread(get_cpunum());
        if (act && act->process) {
            int signo, code;

            switch (scause) {
            case RISCV_EXC_INSN_MISALIGNED:
                signo = SIGBUS;  code = BUS_ADRALN;  break;
            case RISCV_EXC_INSN_ACCESS_FAULT:
                signo = SIGSEGV; code = SEGV_ACCERR; break;
            case RISCV_EXC_ILLEGAL_INSN:
                signo = SIGILL;  code = ILL_ILLOPC;  break;
            case RISCV_EXC_LOAD_MISALIGNED:
            case RISCV_EXC_STORE_MISALIGNED:
                signo = SIGBUS;  code = BUS_ADRALN;  break;
            case RISCV_EXC_LOAD_ACCESS_FAULT:
            case RISCV_EXC_STORE_ACCESS_FAULT:
                signo = SIGSEGV; code = SEGV_ACCERR; break;
            case RISCV_EXC_INSN_PAGE_FAULT:
            case RISCV_EXC_LOAD_PAGE_FAULT:
            case RISCV_EXC_STORE_PAGE_FAULT:
                signo = SIGSEGV; code = SEGV_MAPERR; break;
            default:
                signo = SIGILL;  code = ILL_ILLOPC;  break;
            }

            int code_signo = signo | (code << 8) | (FLTPAGE << 16);
            acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);
            usr_fault(code_signo, act, r_stval());
            __ker_exit();
            /* NOTREACHED */
        }
    }

    /* S-mode exception — diagnostic + halt */
    uint64_t sepc  = r_sepc();
    uint64_t stval = r_stval();

    /*
     * Park every other CPU so its kprintf output does not interleave
     * with our crash dump.  IPI_PARKIT makes the target CPU wfi-spin
     * forever in its IPI handler.  Do this BEFORE force-clearing the
     * kprintf lock: another CPU holding it at this moment will release
     * it (or never run again), and our force-release below finishes
     * the job either way.
     */
    {
        unsigned me = get_cpunum();
        unsigned n  = num_processors;
        unsigned cpu;
        for (cpu = 0; cpu < n; cpu++) {
            if (cpu != me)
                send_ipi(cpu, IPI_PARKIT);
        }
        /* Brief grace period for parks to land before we touch the lock. */
        for (volatile int i = 0; i < 100000; i++) { }
    }

    /* Force-clear kprintf lock — we may have crashed mid-kprintf */
    extern volatile unsigned kprintf_slock;
    __sync_lock_release(&kprintf_slock);

    int from_umode = !(regs->sstatus & SSTATUS_SPP);
    tThread *act = get_active_thread(get_cpunum());
    kprintf("\n*** trap from %s on cpu %d (act=%p tid%d pid%d) ***\n",
            from_umode ? "U-mode" : "S-mode", get_cpunum(),
            (void *)act, act ? (int)act->tid : -1,
            (act && act->process) ? (int)act->process->pid : -1);

    kprintf("  scause: %lu (%s)\n", scause, scause_name(scause));
    kprintf("  sepc:   0x%lx\n", sepc);
    kprintf("  stval:  0x%lx\n", stval);
    kprintf("  ra:     0x%lx\n", regs->gpr[RISCV_REG_RA]);
    kprintf("  sp:     0x%lx\n", regs->gpr[RISCV_REG_SP]);
    kprintf("  gp:     0x%lx\n", regs->gpr[RISCV_REG_GP]);
    kprintf("  tp:     0x%lx\n", regs->gpr[RISCV_REG_TP]);
    kprintf("  s0:     0x%lx\n", regs->gpr[RISCV_REG_FP]);
    kprintf("  s1:     0x%lx\n", regs->gpr[RISCV_REG_S1]);
    kprintf("  a0:     0x%lx  a1: 0x%lx  a2: 0x%lx\n",
            regs->gpr[RISCV_REG_A0],
            regs->gpr[RISCV_REG_A1],
            regs->gpr[RISCV_REG_A2]);
    kprintf("  a3:     0x%lx  a4: 0x%lx  a5: 0x%lx\n",
            regs->gpr[RISCV_REG_A3],
            regs->gpr[RISCV_REG_A4],
            regs->gpr[RISCV_REG_A5]);
    kprintf("  a6:     0x%lx  a7: 0x%lx\n",
            regs->gpr[RISCV_REG_A6],
            regs->gpr[RISCV_REG_A7]);
    kprintf("  t0:     0x%lx  t1: 0x%lx  t2: 0x%lx\n",
            regs->gpr[RISCV_REG_T0],
            regs->gpr[RISCV_REG_T1],
            regs->gpr[RISCV_REG_T2]);
    kprintf("  t3:     0x%lx  t4: 0x%lx  t5: 0x%lx  t6: 0x%lx\n",
            regs->gpr[RISCV_REG_T3],
            regs->gpr[RISCV_REG_T4],
            regs->gpr[RISCV_REG_T5],
            regs->gpr[RISCV_REG_T6]);
    kprintf("  satp:   0x%lx\n", r_satp());
    kprintf("  sstatus:0x%lx (saved)\n", regs->sstatus);

    /*
     * Wide kernel-stack dump for the saved-ra-corruption hunt.
     *
     * Fires on S-mode page faults (scause 12/13/15) — those are the
     * fingerprints of "kernel ret jumped to a bad address".  Walk the
     * thread's kernel stack [sp .. tp] and print every 8-byte slot,
     * annotated for values that look like kernel pointers, user
     * pointers, or known sentinels.  We expect to see the corrupting
     * value (sepc/ra) in at least one slot — that tells us which
     * function's saved-ra got clobbered.
     */
    if (!from_umode &&
        (scause == RISCV_EXC_LOAD_PAGE_FAULT ||
         scause == RISCV_EXC_STORE_PAGE_FAULT ||
         scause == RISCV_EXC_INSN_PAGE_FAULT)) {
        uint64_t sp_v   = regs->gpr[RISCV_REG_SP];
        uint64_t tp_v   = regs->gpr[RISCV_REG_TP];
        uint64_t bad_ra = regs->gpr[RISCV_REG_RA];
        uint64_t klo    = 0xffffffc080000000UL;
        uint64_t khi    = 0xffffffc100000000UL;

        if (sp_v >= klo && tp_v >= klo && tp_v > sp_v &&
            (tp_v - sp_v) <= 0x4000UL /* 16 KiB sanity cap */) {
            kprintf("\n--- kstack window [sp..tp] (frame=%lu bytes) ---\n",
                    tp_v - sp_v);
            uint64_t *p   = (uint64_t *)sp_v;
            uint64_t *end = (uint64_t *)tp_v;
            unsigned off  = 0;
            while (p < end) {
                uint64_t v = *p;
                const char *tag = "    ";
                if (v == bad_ra)        tag = "<RA "; /* matches faulting ra */
                else if (v == tp_v)     tag = "<TP "; /* equals tp */
                else if (v == 0x40116)  tag = "<116"; /* old fingerprint */
                else if (v >= klo && v < khi)
                                        tag = "<k  "; /* kernel pointer */
                else if (v != 0 && v < 0x100000000UL)
                                        tag = "<u  "; /* low VA / user-ish */
                kprintf("  sp+0x%-3x %p  %016lx %s\n",
                        off, (void *)p, v, tag);
                p++;
                off += 8;
            }
            kprintf("--- end kstack window ---\n");

            /* Also dump 64 bytes BELOW sp — that's where the trap frame
             * itself was just built (regs->* came from there) and where
             * the next outer frame's saved area begins. */
            kprintf("--- 64 bytes below sp (trap-frame head) ---\n");
            uint64_t *q = (uint64_t *)(sp_v - 64);
            for (int i = 0; i < 8; i++) {
                kprintf("  sp-0x%02x %p  %016lx\n",
                        64 - i*8, (void *)q, *q);
                q++;
            }
            kprintf("--- end below-sp ---\n");
        } else {
            kprintf("\n[kstack dump skipped: sp/tp out of kernel range or "
                    "frame too large (sp=%lx tp=%lx)]\n", sp_v, tp_v);
        }
    }

    /*
     * Dump the tracelogger ring buffer (if CONFIG_INSTRUMENTATION is
     * on and a buffer has been allocated).  This gives us the last
     * ~hundred trace events leading up to the crash — invaluable for
     * diagnosing SMP races.
     */
    {
        extern void tr_dump_to_console(void);
        tr_dump_to_console();
    }

    cpu_halt();
}
