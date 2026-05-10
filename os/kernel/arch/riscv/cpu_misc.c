/*
 * RISC-V CPU-specific kernel functions.
 *
 * Based on arch/x86_64/cpu_misc.c and old/arch/mips/cpu_misc.c.
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "externs.h"
#include <sys/storage.h>
#include <sbi.h>
#include <cpu_inline.h>

/*
 * CPU specific initialization of syspage pointers & stuff.
 * Nothing RISC-V-specific needed for the standalone kernel test.
 */
void cpu_syspage_init(void)
{
    /* NYI: RISC-V-specific syspage init */
}

/*
 * cpu_thread_init -- initialize a new thread's saved register context.
 *
 * Zeroes the entire register struct, then sets tp (for TLS access)
 * and sstatus (S-mode with SPP=1 for kernel threads; cleared to
 * SPP=0 later by cpu_thread_enter_umode() for user-mode threads).
 *
 * \note Must be called BEFORE SETKIP/SETKSP, since the memset
 *       zeroes the whole reg struct including pc and sp.
 */
void cpu_thread_init(tThread *act, tThread *thp, int align)
{
    (void)act;
    (void)align;

    /* Zero all saved registers so __ker_restore doesn't load garbage.
     * The kernel allocator (object_alloc) does not zero thread structs. */
    memset(&thp->reg, 0, sizeof(thp->reg));

    /* Set tp register in saved context so __ker_restore puts the right TLS */
    thp->reg.gpr[RISCV_REG_TP] = (uintptr_t)thp->un.lcl.tls;

    /* Default to S-mode (SPP=1) — kernel/taskman threads.
     * cpu_thread_enter_umode() clears SPP for user-mode threads. */
    thp->reg.sstatus = SSTATUS_SPP | SSTATUS_SPIE | SSTATUS_SUM;
}

/*
 * CPU specific stuff for putting a thread into execution for the
 * first time. Similar to x86's cpu_thread_waaa.
 */
void cpu_thread_waaa(tThread *thp)
{
    /* Update tp in saved register context to match (re)initialized TLS */
    thp->reg.gpr[RISCV_REG_TP] = (uintptr_t)thp->un.lcl.tls;

    /* Pass the thread argument in a0 (C calling convention) */
    thp->reg.gpr[RISCV_REG_A0] = (uintptr_t)thp->un.lcl.tls->__arg;

    /* Set ra so that returning from the start function lands in __exitfunc
     * (typically __my_thread_exit → pthread_exit) */
    if (thp->un.lcl.tls->__exitfunc)
        thp->reg.gpr[RISCV_REG_RA] = (uintptr_t)thp->un.lcl.tls->__exitfunc;
}

/*
 * CPU specific stuff for allowing a thread to do privileged operations.
 */
void cpu_thread_priv(tThread *thp)
{
    /* NYI: In RISC-V, privilege is mode-based, not flag-based */
    (void)thp;
}

/*
 * CPU specific stuff for destroying a thread.
 */
void cpu_thread_destroy(tThread *thp)
{
    /* On MIPS/x86 this only frees perf counter registers (cpu_free_perfregs).
     * RISC-V has no hardware perf counter save area yet — nothing to do. */
    (void)thp;
}

/*
 * CPU specific stuff for allowing/disallowing alignment faults on a thread.
 */
void cpu_thread_align_fault(tThread *thp)
{
    /* NYI: RISC-V doesn't have a per-thread alignment check flag like x86 AC */
    (void)thp;
}

/* cpu_signal_save/restore removed — signal subsystem eliminated */

/*
 * CPU specific stuff for saving registers needed for interrupt delivery.
 */
void cpu_intr_attach(tInterrupt *itp, tThread *thp)
{
    /* Nothing needed for RISC-V */
    (void)itp;
    (void)thp;
}

/*
 * Copy register set, ensuring no security holes.
 * For RISC-V, this is a simple memcpy since there are no
 * privileged bits in the general register set.
 */
void cpu_greg_load(tThread *thp, CPU_REGISTERS *regs)
{
    thp->reg = *regs;
}

/*
 * CPU specific code to cause a thread to invoke a user function.
 * Similar to MIPS: just set the instruction pointer.
 */
void cpu_invoke_func(tThread *thp, uintptr_t addr)
{
    SETKIP(thp, addr);
}

/*
 * CPU specific stuff for process startup.
 */
/*
 * cpu_thread_enter_umode — reset a thread's register context for
 * user-mode execution.
 *
 * Called from ProcessStartup when a thread that previously ran the
 * kernel ELF loader (in S-mode) is being repurposed as the initial
 * user-mode thread of a process. Its saved GPRs still contain kernel
 * addresses from the loader's stack frame; we zero them to prevent
 * kernel address leaks, then restore PC and SP which ProcessStartup
 * has already set.
 *
 * Sets sstatus so that __ker_restore → sret enters U-mode (SPP=0).
 *
 * \note In the future, a process may start with multiple threads
 *       (OS/2-style). Each thread entering user mode must go through
 *       this function independently.
 */
void cpu_thread_enter_umode(tThread *thp)
{

    /* Save the values ProcessStartup already set */
    uintptr_t saved_pc = thp->reg.pc;
    uintptr_t saved_sp = REGSP(&thp->reg);

    /* Zero all GPRs — the loader left kernel addresses in s0-s11 */
    memset(&thp->reg.gpr, 0, sizeof(thp->reg.gpr));

    /* Restore PC and SP */
    thp->reg.pc = saved_pc;
    SETREGSP(&thp->reg, saved_sp);

    /* Set tp for the user thread's TLS */
    thp->reg.gpr[RISCV_REG_TP] = (uintptr_t)thp->un.lcl.tls;

    /* U-mode: SPP=0, SPIE=1 (enable interrupts after sret), SUM=1,
     * FS=Initial (enable FP instructions in user mode). */
    thp->reg.sstatus = SSTATUS_SPIE | SSTATUS_SUM | SSTATUS_FS_INITIAL;
}

int cpu_console_getc(void)
{
    return sbi_ecall_console_getc();
}

void __attribute__((noreturn)) idle_run_thread(tThread *thp)
{
    uintptr_t sp = KSP(thp);
    uintptr_t ip = KIP(thp);
    uintptr_t ra = CPU_REG_RA(&thp->reg);
    uintptr_t arg = CPU_REG_ARG(&thp->reg, 0);

    __asm__ volatile(
        "mv sp, %0\n"
        "mv ra, %1\n"
        "mv a0, %2\n"
        "jr %3\n"
        :: "r"(sp), "r"(ra), "r"(arg), "r"(ip)
        : "memory"
    );
    __builtin_unreachable();
}

/*
 * CPU specific stuff for cleaning up before rebooting.
 * Uses SBI SRST (System Reset) extension for cold reboot.
 */
void cpu_reboot(void)
{
    sbi_system_reset(SBI_SRST_RESET_TYPE_COLD_REBOOT,
                     SBI_SRST_RESET_REASON_NONE);
    /* If SRST fails, fall back to legacy shutdown */
    SBI_ECALL_0(SBI_EXT_0_1_SHUTDOWN);
}

/*
 * CPU specific stuff for powering off the machine.
 * Uses SBI SRST shutdown — QEMU will exit its process.
 */
void cpu_shutdown(void)
{
    sbi_system_reset(SBI_SRST_RESET_TYPE_SHUTDOWN,
                     SBI_SRST_RESET_REASON_NONE);
    /* If SRST fails, fall back to legacy shutdown */
    SBI_ECALL_0(SBI_EXT_0_1_SHUTDOWN);
}

/*
 * cpu_start_others — start secondary CPUs via SBI HSM.
 * start = address of _smpstart; ~0UL means shutdown (no-op).
 */
void cpu_start_others(uintptr_t start)
{
    if (start == ~0UL)
        return;

    /* SBI needs a physical address; convert if we're running at high VA */
    if (CPU_VADDR_IN_RANGE(start))
        start = CPU_V2P(start);

    extern unsigned hart_ids[];
    for (unsigned i = 0; i < num_processors; i++) {
        unsigned hart = hart_ids[i];
        if (hart != get_cpunum()) {
            long ret = sbi_hart_start(hart, start, hart);
            if (ret == SBI_SUCCESS)
                kprintf("cpu_start_others: hart %u started\n", hart);
            else if (ret != SBI_ERR_ALREADY_AVAILABLE)
                kprintf("cpu_start_others: hart %u failed: %ld\n", hart, ret);
        }
    }
}

/*
 * CPU specific code to force FPU save.
 */
void cpu_force_fpu_save(tThread *thp)
{
    /* NYI */
    (void)thp;
}

/*
 * CPU specific mutex adjustment.
 */
void cpu_mutex_adjust(tThread *thp)
{
    /* Nothing needed for RISC-V */
    (void)thp;
}

/*
 * next_instruction: return address of the next instruction after current PC.
 * Used for single-stepping. Stub for now.
 */
uintptr_t next_instruction(CPU_REGISTERS *ctx)
{
    /* NYI: needs to decode instruction length (2 for compressed, 4 for normal) */
    return ctx->pc + 4;
}

/*
 * RISC-V cause-to-signal mapping table.
 * Maps RISC-V exception causes to signal numbers.
 */
RISCV_CAUSE2SIGMAP_CONST unsigned long __riscv_cause2sig_map[] = {
    0,  /* placeholder — NYI */
};


/*
 * ========================================================================
 * Functions below were moved from kercalls_stub.c (arch-specific code
 * that belongs in the per-CPU source file).
 * ========================================================================
 */

/*
 * ClockCycles — read the RISC-V cycle counter.
 */
uint64_t ClockCycles(void)
{
    uint64_t cycles;
    __asm__ volatile("rdcycle %0" : "=r"(cycles));
    return cycles;
}

/*
 * halt — halt the processor (used by crash/panic paths).
 */
void halt(void)
{
    for (;;) {
        __asm__ volatile("wfi");
    }
}

/*
 * send_ipi — send inter-processor interrupt.
 */
void rdecl send_ipi(unsigned cpu, int cmd)
{
    if (num_processors <= 1)
        return;

    /* Atomically OR cmd into ipicmds[cpu]; fire SBI IPI if first pending cmd */
    if (atomic_set_value((volatile unsigned *)&ipicmds[cpu], (unsigned)cmd) == 0)
        sbi_send_ipi(1UL << cpu, 0);
}

/*
 * smp_flush_tlb — flush TLB across all CPUs.
 */
void rdecl smp_flush_tlb(void)
{
    __asm__ volatile("sfence.vma" ::: "memory");
}

/*
 * cpu_idle — per-CPU idle loop (all CPUs are treated equally).
 * Timer interrupts are enabled so clock_handler runs on all CPUs.
 */
void cpu_idle(unsigned cpu)
{
    /*
     * Ensure get_cpunum() returns the correct hart ID for this CPU.
     * On re-entry from __ker_exit (actives[cpu] was NULL), tp may
     * point to the last dispatched thread's TLS — which can migrate
     * to a different CPU.  Force cpupage into TLS.__reserved2[0]
     * so get_cpunum() is correct for this hart.
     */
    {
        struct _thread_local_storage *tls;
        __asm__ volatile("mv %0, tp" : "=r"(tls));
        tls->__reserved2[0] = cpupageptr[cpu];
    }

    alives[cpu] = 1;

    /* Set PLIC threshold to 0 so this hart can receive external
     * interrupts.  Must be done per-hart. */
    {
        extern void plic_inithart(void);
        plic_inithart();
    }

    /*
     * Enable timer + IPI in sie so wfi wakes on either.
     * Keep global interrupts DISABLED (sstatus.SIE=0) except inside wfi —
     * enabling interrupts while spinning in acquire_kernel() or while
     * setting up actives[] causes trap handler re-entry on the same
     * kernel stack, corrupting the stack frame.
     */
    w_sie(r_sie() | SIE_SSIE | SIE_SEIE |
          (kopt.disable_timer ? 0 : SIE_STIE));

    for (;;) {
        /*
         * Idle state convention: while we're in this loop (no
         * real thread has the CPU), the idle thread for this CPU
         * is conceptually RUNNING.  The state field is flipped to
         * READY just before we dispatch a real thread below, so
         * pidin reflects the real picture.
         */
        if (idle_thp[cpu])
            idle_thp[cpu]->state = STATE_RUNNING;

        tThread *thp = idle_pick_thread(cpu);
        if (thp) {
            if (!thp->process) {
                kprintf("FATAL: cpu_idle cpu=%u picked thread %p tid=%d process=NULL\n",
                        cpu, (void *)thp, thp->tid);
                crash();
            }
            /*
             * Idle is about to be displaced by a real thread.
             * Flip its state to READY so pidin shows it in the
             * ready-to-run bucket, matching QNX's scheduler model.
             */
            if (idle_thp[cpu])
                idle_thp[cpu]->state = STATE_READY;

            set_active_thread(cpu, thp);
            actives_prp[cpu] = thp->process;
            thp->state = STATE_RUNNING;
            thp->runcpu = cpu;

            if (!kopt.disable_timer)
                sbi_set_timer(r_time() + qtimeptr->timer_load);

            __ker_exit();
            /* __ker_exit never returns — the thread resumes from
             * its saved context and eventually re-enters cpu_idle
             * when it blocks and no other thread is runnable. */
        } else {
            /*
             * Drain queued interrupt events before sleeping.
             * timer_expiry queues SIGEV_UNBLOCK via intrevent_add;
             * without draining here, threads blocked on TimerTimeout
             * (e.g. devtext poll loop) never wake up — intrevent_drain
             * is normally only called from __ker_exit, which requires
             * an active thread.
             */
            if (intrevent_pending) {
                acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);
                InterruptEnable();
                intrevent_drain();
                InterruptDisable();
                release_kernel();
                continue;   /* re-check for newly-readied threads */
            }

            /* No thread, no pending events — sleep until interrupt */
            InterruptEnable();
            __asm__ volatile("wfi" ::: "memory");
            InterruptDisable();
        }
    }
}

/*
 * VA offset for switching secondary CPUs from PA to high VA.
 * Stored as a variable because loading a 64-bit constant in RISC-V
 * assembly requires many instructions; a single ld is simpler.
 */
static const uint64_t kern_va_offset __attribute__((used)) = KERNEL_VIRT_BASE;

/*
 * _smpstart — assembly entry point for all CPUs except the boot CPU.
 * Called by SBI HSM with a0=hartid, a1=opaque (also hartid).
 *
 * Sets up MMU, switches to high VA (same as the boot CPU), then
 * calls cpu_idle() at the high VA.  All CPUs are equal — there is
 * no AP/BP distinction.
 */
void __attribute__((naked)) _smpstart(void)
{
    __asm__ volatile(
        /* a0 = hartid from SBI.
         * sscratch = 0 (no U-mode context yet).
         * tp will be set to idle thread's TLS after MMU is enabled
         * (see below, after _actives lookup). */
        "csrw sscratch, zero\n"

        /*
         * Set SSTATUS_SUM so S-mode code on this AP can touch PTE_U
         * pages.  Boot CPU does this in init_cpu(), but APs never
         * reach that function — they jump directly to cpu_idle.
         * Without this, scause=15 faults on user-VA accesses from
         * kernel handlers invoked on behalf of user threads.
         */
        "li   t0, 0x40000\n"            /* SSTATUS_SUM bit */
        "csrs sstatus, t0\n"

        /*
         * Enable MMU — same page tables as the boot CPU.
         * Identity mapping keeps this PA-based code running
         * after satp is written.
         */
        "la   t2, boot_satp_val\n"
        "ld   t2, 0(t2)\n"
        "csrw satp, t2\n"
        "sfence.vma\n"

        /*
         * Load the VA offset (KERNEL_VIRT_BASE) for PA→VA switch.
         * All addresses obtained via `la` below are PA (PC-relative
         * from our PA execution context).  We add the offset to get
         * the corresponding high VA.
         */
        "la   t3, kern_va_offset\n"
        "ld   t3, 0(t3)\n"            /* t3 = KERNEL_VIRT_BASE */

        /* Set stvec to HIGH VA of trap handler */
        "la   t0, __strap_entry\n"
        "add  t0, t0, t3\n"
        "csrw stvec, t0\n"

        /* Set up per-CPU kernel stack (already at high VA) */
        "la   t0, ker_stack\n"
        "add  t0, t0, t3\n"           /* ker_stack VA */
        "slli t1, a0, 3\n"            /* t1 = hartid * 8 */
        "add  t0, t0, t1\n"
        "ld   sp, 0(t0)\n"            /* sp = ker_stack[hartid] */

        /* Set tp = idle thread's TLS, store this AP's cpupage in it.
         * __reserved2[0] (offset 88) must hold cpupageptr[hartid]
         * so that get_cpunum() works when this AP enters kernel C code. */
        "la   t0, _actives\n"
        "add  t0, t0, t3\n"           /* _actives VA */
        "slli t1, a0, 3\n"
        "add  t0, t0, t1\n"
        "ld   t0, 0(t0)\n"            /* t0 = get_active_thread(hartid) */
        "ld   tp, %[tls_off](t0)\n"   /* tp = thp->un.lcl.tls */

        /* Store cpupageptr[hartid] at TLS.__reserved2[0] (offset 88) */
        "la   t0, cpupageptr\n"
        "add  t0, t0, t3\n"           /* cpupageptr VA */
        "slli t1, a0, 3\n"
        "add  t0, t0, t1\n"
        "ld   t0, 0(t0)\n"            /* t0 = cpupageptr[hartid] */
        "sd   t0, 88(tp)\n"           /* TLS.__reserved2[0] = cpupage */

        /*
         * Jump to cpu_idle at its HIGH VA.
         * This is the PA→VA switch point — after this jump, the CPU
         * executes at high VAs just like the boot CPU.
         * a0 still holds hartid.
         */
        "la   t0, cpu_idle\n"
        "add  t0, t0, t3\n"           /* VA of cpu_idle */
        "jr   t0\n"                   /* jump; a0 = hartid */

        /* Should never reach here */
        "1: wfi\n"
        "   j 1b\n"
        :: [tls_off] "i" (__builtin_offsetof(struct thread_entry, un.lcl.tls))
    );
}

/*
 * RISC-V atomic operations (AMO instructions).
 */

#include <atomic.h>

void atomic_set(volatile unsigned *loc, unsigned bits)
{
    __asm__ volatile("amoor.w zero, %1, (%0)"
        :: "r"(loc), "r"(bits) : "memory");
}

void atomic_clr(volatile unsigned *loc, unsigned bits)
{
    __asm__ volatile("amoand.w zero, %1, (%0)"
        :: "r"(loc), "r"(~bits) : "memory");
}

void atomic_add(volatile unsigned *loc, unsigned incr)
{
    __asm__ volatile("amoadd.w zero, %1, (%0)"
        :: "r"(loc), "r"(incr) : "memory");
}

void atomic_sub(volatile unsigned *loc, unsigned decr)
{
    unsigned neg = (unsigned)(-(int)decr);
    __asm__ volatile("amoadd.w zero, %1, (%0)"
        :: "r"(loc), "r"(neg) : "memory");
}

void atomic_toggle(volatile unsigned *loc, unsigned bits)
{
    __asm__ volatile("amoxor.w zero, %1, (%0)"
        :: "r"(loc), "r"(bits) : "memory");
}

unsigned atomic_add_value(volatile unsigned *loc, unsigned incr)
{
    unsigned old;
    __asm__ volatile("amoadd.w.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(incr) : "memory");
    return old;
}

unsigned atomic_sub_value(volatile unsigned *loc, unsigned decr)
{
    unsigned neg = (unsigned)(-(int)decr);
    unsigned old;
    __asm__ volatile("amoadd.w.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(neg) : "memory");
    return old;
}

unsigned atomic_set_value(volatile unsigned *loc, unsigned bits)
{
    unsigned old;
    __asm__ volatile("amoor.w.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(bits) : "memory");
    return old;
}

unsigned atomic_clr_value(volatile unsigned *loc, unsigned bits)
{
    unsigned old;
    __asm__ volatile("amoand.w.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(~bits) : "memory");
    return old;
}

unsigned atomic_toggle_value(volatile unsigned *loc, unsigned bits)
{
    unsigned old;
    __asm__ volatile("amoxor.w.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(bits) : "memory");
    return old;
}

/*
 * 64-bit (doubleword) atomic operations using .d AMO instructions.
 */

void atomic_add_64(volatile unsigned long *loc, unsigned long val)
{
    __asm__ volatile("amoadd.d zero, %1, (%0)"
        :: "r"(loc), "r"(val) : "memory");
}

unsigned long atomic_add_value_64(volatile unsigned long *loc, unsigned long val)
{
    unsigned long old;
    __asm__ volatile("amoadd.d.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(val) : "memory");
    return old;
}

void atomic_sub_64(volatile unsigned long *loc, unsigned long val)
{
    unsigned long neg = (unsigned long)(-(long)val);
    __asm__ volatile("amoadd.d zero, %1, (%0)"
        :: "r"(loc), "r"(neg) : "memory");
}

unsigned long atomic_sub_value_64(volatile unsigned long *loc, unsigned long val)
{
    unsigned long neg = (unsigned long)(-(long)val);
    unsigned long old;
    __asm__ volatile("amoadd.d.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(neg) : "memory");
    return old;
}

void atomic_set_64(volatile unsigned long *loc, unsigned long bits)
{
    __asm__ volatile("amoor.d zero, %1, (%0)"
        :: "r"(loc), "r"(bits) : "memory");
}

unsigned long atomic_set_value_64(volatile unsigned long *loc, unsigned long bits)
{
    unsigned long old;
    __asm__ volatile("amoor.d.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(bits) : "memory");
    return old;
}

void atomic_clr_64(volatile unsigned long *loc, unsigned long bits)
{
    __asm__ volatile("amoand.d zero, %1, (%0)"
        :: "r"(loc), "r"(~bits) : "memory");
}

unsigned long atomic_clr_value_64(volatile unsigned long *loc, unsigned long bits)
{
    unsigned long old;
    __asm__ volatile("amoand.d.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(~bits) : "memory");
    return old;
}

void atomic_toggle_64(volatile unsigned long *loc, unsigned long bits)
{
    __asm__ volatile("amoxor.d zero, %1, (%0)"
        :: "r"(loc), "r"(bits) : "memory");
}

unsigned long atomic_toggle_value_64(volatile unsigned long *loc, unsigned long bits)
{
    unsigned long old;
    __asm__ volatile("amoxor.d.aqrl %0, %2, (%1)"
        : "=r"(old) : "r"(loc), "r"(bits) : "memory");
    return old;
}

/*
 * SMP exchange/compare-exchange using RISC-V LR/SC.
 */
unsigned _smp_xchg(volatile unsigned *loc, unsigned val)
{
    unsigned old;
    __asm__ volatile(
        "amoswap.w.aqrl %0, %1, (%2)"
        : "=r"(old)
        : "r"(val), "r"(loc)
        : "memory"
    );
    return old;
}

unsigned _smp_cmpxchg(volatile unsigned *loc, unsigned old, unsigned new)
{
    unsigned prev, tmp;
    __asm__ volatile(
        "1: lr.w.aq %0, (%2)\n"
        "   bne %0, %3, 2f\n"
        "   sc.w.rl %1, %4, (%2)\n"
        "   bnez %1, 1b\n"
        "2:"
        : "=&r"(prev), "=&r"(tmp)
        : "r"(loc), "r"(old), "r"(new)
        : "memory"
    );
    return prev;
}

unsigned _mux_smp_cmpxchg(volatile unsigned *loc, unsigned old, unsigned new)
{
    return _smp_cmpxchg(loc, old, new);
}

/*
 * 64-bit (unsigned long) variants for LP64.
 */
unsigned long _smp_xchg_ul(volatile unsigned long *loc, unsigned long val)
{
    unsigned long old;
    __asm__ volatile(
        "amoswap.d.aqrl %0, %1, (%2)"
        : "=r"(old)
        : "r"(val), "r"(loc)
        : "memory"
    );
    return old;
}

unsigned long _mux_smp_cmpxchg_ul(volatile unsigned long *loc,
                                   unsigned long old, unsigned long new)
{
    unsigned long prev, tmp;
    __asm__ volatile(
        "1: lr.d.aq %0, (%2)\n"
        "   bne %0, %3, 2f\n"
        "   sc.d.rl %1, %4, (%2)\n"
        "   bnez %1, 1b\n"
        "2:"
        : "=&r"(prev), "=&r"(tmp)
        : "r"(loc), "r"(old), "r"(new)
        : "memory"
    );
    return prev;
}

/*
 * arch_timer_value — remaining ticks until next interrupt.
 * Only used by profiling/debug, not critical for basic operation.
 */
unsigned arch_timer_value(struct qtime_entry *qtp)
{
    (void)qtp;
    return 0;
}

/*
 * arch_timer_reload — re-arm the timer each tick.
 * Called at the top of clock_handler(). Must return 1 so
 * clock_handler() proceeds (returning 0 would bail out immediately).
 */
int arch_timer_reload(struct qtime_entry *qtp)
{
    if (!kopt.disable_timer)
        sbi_set_timer(r_time() + qtp->timer_load);
    return 1;                 /* must stay 1 or clock_handler bails out */
}

/*
 * arch_timer_load — initial timer setup.
 * Called from clock_resolution() to program the first deadline
 * and enable the timer interrupt.
 */
int arch_timer_load(struct qtime_entry *qtp)
{
    if (!kopt.disable_timer) {
        sbi_set_timer(r_time() + qtp->timer_load);
        w_sie(r_sie() | SIE_STIE);
    }
    return 1;
}

/*
 * mmu_set_domain — MMU domain control (ARM concept, no-op on RISC-V).
 */
void mmu_set_domain(unsigned domain)
{
    (void)domain;
}

/*
 * cpu_debug stubs — debug/breakpoint support.
 */
int rdecl cpu_debug_sstep(tDebug *dep, tThread *thp)
{
    (void)dep;
    (void)thp;
    return 0;
}

int rdecl cpu_debug_brkpt(tDebug *dep, tBreakpoint *bpp)
{
    (void)dep;
    (void)bpp;
    return 0;
}

void rdecl cpu_debug_attach_brkpts(tDebug *dep)
{
    (void)dep;
}

void rdecl cpu_debug_detach_brkpts(tDebug *dep)
{
    (void)dep;
}

int rdecl cpu_debug_fault(tDebug *dep, tThread *thp, siginfo_t *info, unsigned *pflags)
{
    (void)dep;
    (void)thp;
    (void)info;
    (void)pflags;
    return 0;
}

int rdecl cpu_debug_get_altregs(tThread *thp, debug_altreg_t *regs)
{
    (void)thp;
    (void)regs;
    return ENOSYS;
}

int rdecl cpu_debug_set_altregs(tThread *thp, debug_altreg_t *regs)
{
    (void)thp;
    (void)regs;
    return ENOSYS;
}

int rdecl cpu_debug_set_perfregs(tThread *thp, debug_perfreg_t *regs)
{
    (void)thp;
    (void)regs;
    return ENOSYS;
}

int rdecl cpu_debug_get_perfregs(tThread *thp, debug_perfreg_t *regs)
{
    (void)thp;
    (void)regs;
    return ENOSYS;
}

unsigned cpu_perfreg_id(void)
{
    return 0;
}

void rdecl cpu_save_perfregs(void *regs)
{
    (void)regs;
}

void rdecl cpu_restore_perfregs(void *regs)
{
    (void)regs;
}

void rdecl cpu_free_perfregs(tThread *thp)
{
    (void)thp;
}

void rdecl cpu_debug_init_perfregs(void)
{
}

extern unsigned hart_ids[];
#include "ksymtab.h"
EXPORT_SYMBOL(_mux_smp_cmpxchg_ul);
EXPORT_SYMBOL(_smp_xchg_ul);
EXPORT_SYMBOL(cpu_start_others);
EXPORT_SYMBOL(_smpstart);
EXPORT_SYMBOL(send_ipi);
EXPORT_SYMBOL(hart_ids);
