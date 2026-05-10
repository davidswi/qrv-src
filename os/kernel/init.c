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
#include <cpu_inline.h>    /* chk_kernel_sp() */

/*
 * TODO: document
 */
static void init_soul(tSoul * sp)
{
    (void) object_grow(sp);
}


/*
 * TODO: document
 */
void init_objects()
{
    tProcess *prp;
    tThread *thp;
    unsigned i;
    unsigned ker_stack_size;
    uintptr_t ker_sp;
    tDispatch *dpp;

    // Link all vectors off the query vector.
    vector_add(&query_vector, &soul_vector, 0);
    vector_add(&query_vector, &process_vector, 0);
    vector_add(&query_vector, &interrupt_vector, 0);
    vector_add(&query_vector, &vthread_vector, 0);
    vector_add(&query_vector, &chgbl_vector, 0);

    // Create all the objects.
    init_soul(&process_souls);  // Allocate the min number of processes
    init_soul(&thread_souls);   // Allocate the min number of threads
    init_soul(&channel_souls);  // Allocate the min number of channels
#ifdef CONFIG_ASYNC_MSG
    init_soul(&chasync_souls);  // Allocate the min number of async channels
#endif
    init_soul(&chgbl_souls);    // Allocate the min number of gbl channels
    init_soul(&connect_souls);  // Allocate the min number of connects
    init_soul(&pulse_souls);    // Allocate the min number of pulses
    init_soul(&sync_souls);     // Allocate the min number of syncs
    init_soul(&syncevent_souls);    // Allocate the min number of syncevents
    init_soul(&interrupt_souls);    // Allocate the min number of interrupts
    init_soul(&timer_souls);    // Allocate the min number of timers
    init_soul(&credential_souls);   // Allocate the min number of credentials
    init_soul(&ssinfo_souls);   // Allocate the min number of ss schedinfos
    init_soul(&threadname_souls);   // Allocate the min number of thread name souls

    // Create all hash tables
    sync_hash.table = _scalloc((sync_hash.mask + 1) * sizeof(tSync *));

    // Allocate the process table mapping vector. Reserves first slot.
    vector_add(&process_vector, 0, process_souls.min);  // Pregrow vector

    // Create a process container for all the kernel threads.
    prp = object_alloc(NULL, &process_souls);
    vector_add(&process_vector, prp, 0);    // Stuff slot 0 so any attempt to use faults
    procnto_prp = prp;
    prp->pgrp = prp->pid = vector_add(&process_vector, prp, 1);

    prp->cred = credential_list = object_alloc(NULL, &credential_souls);
    prp->cred->next = NULL;
    prp->cred->links = 1;
    prp->seq = 1;

    // init the getrlimit/setrlimit stuff
    for (i = 0; i < RLIM_NLIMITS; i++) {
        prp->rlimit_vals_soft[i] = prp->rlimit_vals_hard[i] = RLIM_INFINITY;
    }

    // override the max file descriptor entry
    prp->rlimit_vals_soft[RLIMIT_NOFILE] = prp->rlimit_vals_hard[RLIMIT_NOFILE] = kopt.max_fds;

    // make sure we have a big limit for cpu time
    prp->max_cpu_time = RLIM64_INFINITY;

    prp->start_time = qtimeptr->nsec_tod_adjust;
    if (kopt.limits_max[0]) {
        prp->limits = object_alloc(0, &limits_souls);
        prp->limits->links = 1;
        memcpy(prp->limits->max, kopt.limits_max, sizeof(prp->limits->max));
    }
    prp->flags = QRV_FLG_PROC_RING0 | QRV_FLG_PROC_SLEADER | QRV_FLG_PROC_NOCLDSTOP;
    prp->num_active_threads = num_processors;
    prp->boundary_addr = VM_KERN_SPACE_BOUNDARY;
    /* Signal ignore/queue masks removed — signal subsystem eliminated */

    /* Alloc space for all the kernel stacks, with a 4KB guard page
     * below each stack.  The guard page PTE is invalidated so any
     * access triggers a page fault (immediate stack overflow detection).
     *
     * Layout per CPU (stack grows down):
     *   [guard 4KB] [usable stack KER_STACK_NBYTES]
     */
    ker_stack_size = (KER_STACK_NBYTES + __PAGESIZE) * num_processors;
    run_ker_stack_bot = (uintptr_t) _scalloc(ker_stack_size);
    run_ker_stack_top = run_ker_stack_bot + ker_stack_size;
    ker_sp = STACK_INIT(run_ker_stack_bot, ker_stack_size);

    // Initialize scheduler and default dispatch queue
    dpp = init_scheduler();
    prp->default_dpp = dpp;

    /* Build LEGAL_CPU_BITMASK from hart_ids[] */
    {
        extern unsigned hart_ids[];
        unsigned mask = 0;
        for (unsigned k = 0; k < num_processors; k++)
            mask |= (1U << hart_ids[k]);
        legal_cpu_bitmask = mask;
    }

    /*
     * Create idle threads — one per CPU, indexed by hart ID.
     *
     * hart_ids[] is populated by the FDT parser in startup and
     * contains the actual RISC-V hart IDs.  We use these directly
     * as indices into actives[], ker_stack[], cpupageptr[], etc.
     * No logical-to-physical CPU mapping — hart IDs are the only
     * CPU identifiers in the system.
     */
    {
        extern unsigned hart_ids[];

        i = 0;
        do {
            unsigned cpu = hart_ids[i];
            uintptr_t stack_top;
            void *dummy __attribute__ ((unused));

        thp = object_alloc(NULL, &thread_souls);
        memset(thp, 0, sizeof(*thp));
        thp->tid = (uint32_t)vector_add(&prp->threads, thp, 0); /* always succeeds at init */
        thp->state = STATE_RUNNING;
        thp->process = prp;
        thp->runcpu = cpu;
        // We can leave default_runmask to zero for inheritance
        thp->runmask = ~(1U << cpu);
        thp->last_chid = -1;
        thp->policy = SCHED_RR;
        thp->sched_flags = 0;
        thp->dpp = thp->orig_dpp = dpp;
        thp->type = TYPE_THREAD;
        thp->flags = QRV_FLG_THR_NOMULTISIG | QRV_FLG_THR_WAAA;
        /*
         * Idle priority is 0 — the reserved "only run when nothing
         * else is ready" slot.  Matches QNX 6.4 / QNX 8 convention
         * and the IDLE sentinel used by chk_dispatch below.
         *
         * User ThreadCreate enforces priority > 0 (ker_thread.c),
         * so no user thread can compete with idle at this priority.
         */
        thp->real_priority = thp->priority = 0;
        thp->start_time = prp->start_time;
        thp->un.lcl.stackaddr = (void *) _smalloc(sizeof(startup_stack));
        thp->un.lcl.stacksize = sizeof(startup_stack);
        stack_top = STACK_INIT((uintptr_t) thp->un.lcl.stackaddr, thp->un.lcl.stacksize);
        STACK_ALLOC(thp->un.lcl.tls, stack_top, stack_top, sizeof(struct _thread_local_storage));
        memset(thp->un.lcl.tls, 0, sizeof(struct _thread_local_storage));
        thp->un.lcl.tls->__errptr = &thp->un.lcl.tls->__errval;
        thp->un.lcl.tls->__flags = PTHREAD_CANCEL_DISABLE;
        thp->un.lcl.tls->__pid = 1;  /* kernel process */
        thp->un.lcl.tls->__tid = (int)(thp->tid + 1); /* tid+1 fits in int */
        /*
         * Give idle threads a sentinel __exitfunc.  Idle threads
         * themselves never exit, but they're the first threads in
         * the process: prp->valid_thp below is set to the last idle
         * thread, and thread_specret() in nano_thread.c copies
         * __exitfunc from valid_thp into any child whose TLS didn't
         * get an explicit hook.  Without this, such children inherit
         * NULL and crash silently at pc=0 when their entry returns.
         */
        {
            extern void kernel_thread_exit_fallback(void *arg);
            thp->un.lcl.tls->__exitfunc = kernel_thread_exit_fallback;
        }
        thp->un.lcl.tls->__owner = (unsigned)
            ((thp->un.lcl.tls->__pid << 16) | thp->un.lcl.tls->__tid) & ~QRV_SYNC_WAITING;
        thp->un.lcl.tls->__stackaddr = thp->un.lcl.stackaddr;
        STACK_ALLOC(dummy, stack_top, stack_top, STACK_INITIAL_CALL_CONVENTION_USAGE);
        cpu_thread_init(NULL, thp, kopt.align_fault);
        SETKSP(thp, stack_top);
        SETKIP(thp, &idle);

        set_active_thread(cpu, thp);
        actives_prp[cpu] = prp;
        idle_tls[cpu] = thp->un.lcl.tls;
        idle_thp[cpu] = thp;

        STACK_ALLOC(dummy, ker_stack[cpu], ker_sp, STACK_INITIAL_CALL_CONVENTION_USAGE);
        chk_kernel_sp((uintptr_t)ker_stack[cpu], "init:ker_stack[cpu]");
        STACK_ALLOC(dummy, ker_sp, ker_sp, KER_STACK_NBYTES);
        /* Guard page: skip 4KB and invalidate its PTE */
        ker_sp -= __PAGESIZE;
        {
            extern void kernel_guard_page(uintptr_t va);
            kernel_guard_page((uintptr_t)ker_sp);
        }
        } while (++i < num_processors);
    }
    prp->valid_thp = thp;
}

/*
 * init_memmgr — bootstrap: set pagesize and wire emm_mmap/emm_munmap.
 *
 * The full memmgr dispatch table is replaced by taskman's pageman_init_mem
 * later.  During early boot, only mmap/munmap are needed (called from
 * nano_alloc when the pregrow pool is exhausted).
 */
extern int emm_mmap(tProcess *, uintptr_t, size_t, int, int,
                    tPathMgrObject *, uint64_t, size_t, size_t, int,
                    void **, size_t *);
extern int emm_munmap(tProcess *, uintptr_t, size_t, int);
extern tPathMgrObject *emm_vaddr_to_memobj(tProcess *, void *, paddr_t *, int);

void init_memmgr(void)
{
    memset(&memmgr, 0, sizeof(memmgr));
    memmgr.pagesize = privateptr->pagesize;
    memmgr.mmap = emm_mmap;
    memmgr.munmap = emm_munmap;
    memmgr.vaddr_to_memobj = emm_vaddr_to_memobj;
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(init_memmgr);
EXPORT_SYMBOL(legal_cpu_bitmask);
#endif
