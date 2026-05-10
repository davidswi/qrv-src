/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include "externs.h"


void kerext_soul_compact(unsigned *n)
{
    tSoul *soulp;
    tThread *act = get_active_thread(get_cpunum());
    unsigned index = *n;

    if ((soulp = vector_search(&soul_vector, index, &index)) == NULL) {
        lock_kernel();
        SETKSTATUS(act, -1);
        return;
    }

    lock_kernel();
    object_compact(soulp);
    SETKSTATUS(act, index);
}


void *start_kernel_threads(void *dummy)
{
#if CONFIG_PROCESSORS_MAX > 1
    int i;
    uint64_t min_cycle = ULLONG_MAX;

    {
        extern unsigned hart_ids[];
        for (i = 0; i < num_processors; i++) {
            unsigned h = hart_ids[i];
            if (clockcycles_offset[h] < min_cycle)
                min_cycle = clockcycles_offset[h];
        }
        for (i = 0; i < num_processors; i++) {
            clockcycles_offset[hart_ids[i]] -= min_cycle;
        }
    }
#endif
    clock_start(QRV_TICKSIZE_DEFAULT);

    /*
     * Bind to SYSMGR_PID so the resmgr framework recognises _IO_MMAP
     * messages from taskman (pid 1).  ProcessBind(0) unbinds after.
     */
    ProcessBind(SYSMGR_PID);
    ProcessBind(0);

    ker_start_taskman();

    /*
     * In the real system, start_kernel_threads runs in its own thread
     * and destroys itself here. In our single-thread bring-up, we must
     * NOT destroy the only thread. If ker_start_taskman returns (e.g.
     * taskman_main's message_start failed), fall through to the WFI
     * loop in idle().
     */
    return NULL;
}

#if !defined(CONFIG_SHOW_IDLE) && CONFIG_PROCESSORS_MAX > 1 && !defined(NDEBUG)
#define CONFIG_SHOW_IDLE
#endif

static void loop(void)
{
#if defined(CONFIG_SHOW_IDLE) && defined(__X86__)
    unsigned i;
    unsigned col = 0;
    char *cp = _syspage_ptr->un.x86.real_addr;
#endif

    for (;;) {

#if defined(CONFIG_SHOW_IDLE) && defined(__X86__)
        col = (col + 1) % 75;
        if (kopt.loglevel > 2) {
            for (i = 100000; i; --i) {
                ++cp[0xb8000 + 2 * (col + 5) + get_cpunum() * 160];
                if (i > 100000)
                    DebugKDBreak();
            }
        }
#endif

        if (!kopt.nohalt) {
            __Ring0(kerext_idle, interrupt_level[HOOK_TO_LEVEL(QRV_HOOK_IDLE)].queue);
        }
    }
}

/*
 * kernel_thread_exit_fallback — default __exitfunc for threads whose
 * TLS was not set up with a user-space exit hook (typically
 * __my_thread_exit from libc).
 *
 * Idle threads are the canonical case: init.c creates them with a
 * zeroed TLS, never calls pthread_create on their behalf, and
 * consequently __exitfunc stays NULL.  Any child thread that later
 * inherits __exitfunc from valid_thp (see thread_specret in
 * nano_thread.c) would inherit NULL too, and when such a child's
 * top-level entry function returns it dereferences ra=0, causing a
 * silent pc=0 fetch fault.
 *
 * Pointing the idle thread's __exitfunc at this routine turns that
 * silent crash into a diagnostic one: any thread reaching this path
 * is a bug (entry function shouldn't return without going through
 * __my_thread_exit), so we log who got here and halt.
 */
void __attribute__((noreturn)) kernel_thread_exit_fallback(void *arg)
{
    unsigned cpu = get_cpunum();
    tThread *act = get_active_thread(cpu);

    kprintf("FATAL: thread exited without __exitfunc set "
            "(arg=%p cpu=%u tid=%d pid=%d)\n",
            arg, cpu,
            act ? (int)act->tid : -1,
            (act && act->process) ? (int)act->process->pid : -1);
    crash();
    /* crash_halt is not annotated noreturn; loop forever to satisfy
     * the compiler's noreturn analysis. */
    for (;;)
        __asm__ volatile("wfi" ::: "memory");
}

struct idle_stack {
    uint64_t stack[(IDLE_STACK_NBYTES + sizeof(struct _thread_local_storage)) / sizeof(uint64_t)];
};

void idle_release_stack(void *data)
{
    tThread *act = (tThread *) data;
    struct _thread_local_storage *tls;
    struct idle_stack *isp;
    uintptr_t stack_top;
    uintptr_t new_sp;
    void *dummy;

    lock_kernel();

    isp = _scalloc(sizeof(*isp));

    /* load new stack pointer */
    stack_top = STACK_INIT((uintptr_t) isp, sizeof(*isp));
    STACK_ALLOC(tls, new_sp, stack_top, sizeof(struct _thread_local_storage));
    STACK_ALLOC(dummy, new_sp, new_sp, STACK_INITIAL_CALL_CONVENTION_USAGE);
    (void)dummy;
    SETKSP(act, new_sp);
    SETKIP_FUNC(act, loop);
    tls->__flags = PTHREAD_CANCEL_DISABLE;
    tls->__errptr = &tls->__errval;

    _sfree(act->un.lcl.stackaddr, act->un.lcl.stacksize);
    act->un.lcl.tls = tls;
    act->un.lcl.stackaddr = (void *) isp;
    act->un.lcl.stacksize = sizeof(*isp);
}

/*
 * idle_thread_init — finish setup for a new thread.
 *
 * In normal QNX, thread_specret() runs during specialret (kernel exit)
 * to allocate stack, initialize TLS, and set registers. But specialret
 * uses global state (inkernel, inspecret, queued_event_priority) that
 * can't be touched from a secondary CPU without corrupting other CPUs.
 *
 * This function does the same essential work without any globals.
 * Called from cpu_idle() for threads with QRV_FLG_THR_WAAA set.
 */
void idle_thread_init(tThread *thp)
{
    struct _thread_local_storage *tsp;
    const struct _thread_attr *attr;
    uintptr_t stack_top, new_sp;
    void *init_cc;

    attr = thp->args.wa.real_attr;

    /* Allocate stack if not provided */
    if (!(thp->flags & QRV_FLG_THR_ALLOCED_STACK)) {
        if (attr) {
            thp->un.lcl.stackaddr = attr->stackaddr;
            thp->un.lcl.stacksize = attr->stacksize;
        }
        if (thp->un.lcl.stacksize == 0)
            thp->un.lcl.stacksize = DEF_PHYSICAL_THREAD_STACKSIZE;
        if (!thp->un.lcl.stackaddr) {
            thp->un.lcl.stackaddr = _scalloc(thp->un.lcl.stacksize);
            if (!thp->un.lcl.stackaddr)
                crash();
        }
        thp->flags |= QRV_FLG_THR_ALLOCED_STACK;
    }

    /* Make thread lookups valid */
    vector_flag(&thp->process->threads, (unsigned)thp->tid, 0);
    thp->args.wa.attr = 0;

    /* Set up stack and TLS */
    stack_top = STACK_INIT((uintptr_t)thp->un.lcl.stackaddr,
                           thp->un.lcl.stacksize);
    STACK_ALLOC(thp->un.lcl.tls, new_sp, stack_top,
                sizeof *thp->un.lcl.tls);
    STACK_ALLOC(init_cc, new_sp, new_sp,
                STACK_INITIAL_CALL_CONVENTION_USAGE);
    SETKSP(thp, new_sp);

    tsp = thp->un.lcl.tls;
    memset(tsp, 0, sizeof(*tsp));
    if (STACK_INITIAL_CALL_CONVENTION_USAGE)
        memset(init_cc, 0, STACK_INITIAL_CALL_CONVENTION_USAGE);

    if (attr) {
        tsp->__flags = attr->flags & (PTHREAD_CSTATE_MASK | PTHREAD_CTYPE_MASK);
        thp->args.wa.exitfunc = attr->exitfunc;
    }
    tsp->__arg = thp->args.wa.arg;
    DBGOUT("idle_thread_init: wa.arg=%p tls->__arg=%p\n",
           thp->args.wa.arg, tsp->__arg);
    tsp->__exitfunc = thp->args.wa.exitfunc;
    if (tsp->__exitfunc == NULL && thp->process->valid_thp != NULL)
        tsp->__exitfunc = thp->process->valid_thp->un.lcl.tls->__exitfunc;
    tsp->__errptr = &tsp->__errval;
    tsp->__stackaddr = (uint8_t *)thp->un.lcl.stackaddr;
    tsp->__pid = thp->process->pid;
    tsp->__tid = (int)(thp->tid + 1); /* tid+1 fits in int */
    tsp->__owner = SYNC_OWNER(thp);

    cpu_thread_waaa(thp);

    /* Let the parent thread continue if it's waiting */
    if (thp->join && thp->join->state == STATE_WAITTHREAD) {
        ready(thp->join);
        thp->join = NULL;
    }

    thp->flags &= ~QRV_FLG_THR_WAAA;
}

/*
 * idle_pick_thread — find a READY thread on the dispatch queue for the given CPU.
 * Called from cpu_idle() in the full-scheduler path.
 * Returns NULL if nothing available.
 * Uses dispatch_lock/unlock (shared with CPU 0's scheduler).
 */
tThread *idle_pick_thread(unsigned cpu)
{
    tDispatch *dpp;
    tThread *thp;

    /* SMP dispatch gate: APs stay idle until explicitly enabled */
    if (!smp_dispatch_enabled)
        return NULL;

    /*
     * Acquire the kernel to serialize with ready_default(),
     * block_and_ready_default(), resched_default(), etc. which
     * all modify the dispatch queue while the kernel is held.
     *
     * On success, the kernel remains held — the caller (cpu_idle)
     * passes it to __ker_exit which releases it just before
     * restoring the thread's context.  On failure (no thread),
     * we release before returning.
     */
    acquire_kernel(INKERNEL_NOW | INKERNEL_LOCK);

    /* Verify this CPU actually owns the kernel */
    {
        unsigned ik = get_inkernel();
        if (!(ik & INKERNEL_NOW) || ((ik >> 24) != cpu)) {
            kprintf("FATAL: idle_pick_thread cpu=%u but inkernel=%#x (owner=%u)\n",
                    cpu, ik, ik >> 24);
            crash();
        }
    }

    /* Get the system dispatch queue from procnto_prp. */
    if (procnto_prp)
        dpp = procnto_prp->default_dpp;
    else
        dpp = NULL;
    if (!dpp) {
        release_kernel();
        return NULL;
    }

    for (int pri = NUM_PRI - 1; pri >= 0; pri--) {
        if (!DISPATCH_ISSET(dpp, pri))
            continue;
        for (thp = DISPATCH_THP(dpp, pri); thp; thp = thp->next.thread) {
            if (thp->state == STATE_READY && (thp->runmask & (1u << cpu)) == 0) {
                LINK3_REM(DISPATCH_LST(dpp, thp->priority), thp, tThread);
                if (!DISPATCH_THP(dpp, thp->priority))
                    DISPATCH_CLR(dpp, thp);
                return thp;
            }
        }
    }

    /*
     * Bitmap and dispatch lists say nothing is ready.
     * Last resort: scan ALL threads in the system for orphaned
     * READY threads (state=READY but not in any dispatch queue).
     */
    if (procnto_prp) {
        for (int t = 0; t < procnto_prp->threads.nentries; t++) {
            thp = vector_lookup(&procnto_prp->threads, (unsigned)t);
            if (thp && thp->state == STATE_READY &&
                (thp->runmask & (1u << cpu)) == 0) {
                kprintf("ORPHAN FIX: tid=%d pid=%d pri=%d\n",
                        thp->tid, thp->process->pid, thp->priority);
                return thp;
            }
        }
    }

    release_kernel();
    return NULL;
}

void idle(void)
{
    unsigned cpu;

    cpu = get_cpunum();

    alives[cpu] = 1;

    start_kernel_threads(NULL);

    /*
     * message_start uses POOL_FLAG_RESERVE and returns;
     * the boot thread enters cpu_idle to dispatch pool threads.
     */
    cpu_idle(cpu);
}
