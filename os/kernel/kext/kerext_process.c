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

struct kerargs_process_create {
    pid_t parent_pid;
    void *lcp;
};

static void kerext_process_create(void *data)
{
    struct kerargs_process_create *kap = data;
    pid_t pid;
    tProcess *prp, *parent;
    tThread *act = get_active_thread(get_cpunum());
    int status, i;
    struct _cred_info info;

    if ((parent = lookup_pid(kap->parent_pid)) == NULL) {
        kererr(act, ESRCH);
        return;
    }

    if (parent->num_processes >= parent->rlimit_vals_soft[RLIMIT_NPROC]) {
        kererr(act, EAGAIN);
        return;
    }

    lock_kernel();

    // Check that we haven't run out of process vector entries
    // The process index & PID_MASK should never be all zeros
    // or all ones. All ones could cause SYNC_*() to return
    // valid looking numbers from an uninitialized sync.
    if ((process_vector.nentries - process_vector.nfree) >= PID_MASK - 1) {
        kererr(act, EAGAIN);
        return;
    }

    // Alloc a process entry.
    if ((prp = object_alloc(NULL, &process_souls)) == NULL) {
        kererr(act, ENOMEM);
        return;
    }

    if (kap->parent_pid) {
        prp->flags = QRV_FLG_PROC_LOADING | QRV_FLG_PROC_NOZOMBIE | QRV_FLG_PROC_RING0;
        prp->lcp = kap->lcp;
    }
    snap_time(&prp->start_time, 1);

    // Allocate a vector for 1 thread but don't get a thread entry.
    if (vector_add(&prp->threads, NULL, 1) == -1) {
        object_free(NULL, &process_souls, prp);
        kererr(act, ENOMEM);
        return;
    }

    // Add process to the process table vector.
    if ((pid = vector_add(&process_vector, prp, 0)) == -1) {
        vector_free(&prp->threads);
        object_free(NULL, &process_souls, prp);
        kererr(act, ENOMEM);
        return;
    }

    prp->boundary_addr = VM_KERN_SPACE_BOUNDARY;
    prp->pid = pid | pid_unique;    // adjust pid_unique during process destroy
    // Call out to allow memory manager to initialize the address space
    if ((status = memmgr.mcreate(prp)) != EOK) {
        vector_rem(&process_vector, PINDEX(pid));
        vector_free(&prp->threads);
        object_free(NULL, &process_souls, prp);
        kererr(act, status);
        return;
    }

    // Inherit parents information
    info = parent->cred->info;
    info.sgid = parent->cred->info.egid;
    info.suid = 0;              // The loader will set to euid after loading...
    cred_set(&prp->cred, &info);
    prp->seq = 1;

    // inherit setrlimit/getrlimit settings
    for (i = 0; i < RLIM_NLIMITS; i++) {
        prp->rlimit_vals_soft[i] = parent->rlimit_vals_soft[i];
        prp->rlimit_vals_hard[i] = parent->rlimit_vals_hard[i];
    }
    prp->max_cpu_time = parent->max_cpu_time;

    // stop core file generation if RLIMIT_CORE is 0
    if (prp->rlimit_vals_soft[RLIMIT_CORE] == 0) {
        prp->flags |= QRV_FLG_PROC_NOCOREDUMP;
    }

    // Inherit default dispatch queue from creating thread.
    prp->default_dpp = act->dpp;

    prp->pgrp = parent->pgrp;
    prp->umask = parent->umask;
    if ((prp->limits = lookup_limits(parent->cred->info.euid)) || (prp->limits = parent->limits)) {
        prp->limits->links++;
    }

    if ((prp->session = parent->session)) {
        atomic_add(&prp->session->links, 1);
    }

    // Link the new process in as a child of its creator.
    prp->child = NULL;
    prp->parent = parent;
    prp->sibling = parent->child;
    parent->child = prp;
    ++parent->num_processes;
    _TRACE_PR_EMIT_CREATE(prp);
    SETKSTATUS(act, prp);
}

tProcess *ProcessCreate(pid_t parent_pid, void *lcp)
{
    struct kerargs_process_create data;

    data.parent_pid = parent_pid;
    data.lcp = lcp;

    return (tProcess *) __Ring0(kerext_process_create, &data);
}


static void kerext_process_destroyall(void *data)
{
    pid_t pid = (pid_t)(uintptr_t) data;
    tThread *act = get_active_thread(get_cpunum());
    tThread *thp;
    tProcess *prp;

    if ((prp = lookup_pid(pid)) == NULL) {
        kererr(act, ESRCH);
        return;
    }

    lock_kernel();
    if ((thp = prp->valid_thp) != NULL) {
        thread_destroyall(thp);
        if (thp->state == STATE_STOPPED)
            ready(thp);
    }

    SETKSTATUS(act, 0);
}

int ProcessDestroyAll(pid_t pid)
{
    return (int)(__Ring0(kerext_process_destroyall, (void *)(uintptr_t) pid));
}


static void kerext_process_destroy(void *data)
{
    tProcess *prp, *parent, *child;
    pid_t pid = (pid_t)(uintptr_t) data;
    tThread *act = get_active_thread(get_cpunum());

    lock_kernel();

    if (!(prp = vector_lookup(&process_vector, PINDEX(pid)))) {
        kererr(act, ESRCH);
        return;
    }

    if (prp->querying) {
        // Some proc thread is looking at the process fields
        // (a QueryOject() has been done on it). We have to wait
        // before we can destroy the process and free the memory
        SETKSTATUS(act, 0);
        return;
    }

    _TRACE_PR_EMIT_DESTROY(prp, pid);

    // retarget all children to PROC
    if ((child = prp->child)) {
        tProcess *proc = sysmgr_prp;

        do {
            //Loop might take a while - give intr queue a chance to drain.
            KEREXT_PREEMPT(act);

            prp->child = child->sibling;
            if (procmgr.process_threads_destroyed) {
                if (((child->flags & (QRV_FLG_PROC_LOADING | QRV_FLG_PROC_TERMING | QRV_FLG_PROC_ZOMBIE)) ==
                     QRV_FLG_PROC_ZOMBIE) || (child->flags & QRV_FLG_PROC_NOZOMBIE)) {
                    struct sigevent ev;

                    child->flags &= ~(QRV_FLG_PROC_ZOMBIE | QRV_FLG_PROC_WAITINFO);
                    (*procmgr.process_threads_destroyed) (child, &ev);
                    sigevent_proc(&ev);
                }
            }
            child->parent = proc;
            child->sibling = proc->child;
            proc->child = child;
            --prp->num_processes;
            ++proc->num_processes;
        } while ((child = prp->child));
    }

    vector_rem(&process_vector, PINDEX(pid));
    prp->pid = 0;  /* clear so assertion below confirms removal */

    // Remove the thread vector
    if (prp->threads.nentries && prp->threads.nentries == prp->threads.nfree)
        vector_free(&prp->threads);

    // Remove the timer vector
    if (prp->timers.nentries && prp->timers.nentries == prp->timers.nfree)
        vector_free(&prp->timers);

    // Remove the fd vector
    if (prp->fdcons.nentries && prp->fdcons.nentries == prp->fdcons.nfree)
        vector_free(&prp->fdcons);

    // Remove the channel vector
    if (prp->chancons.nentries && prp->chancons.nentries == prp->chancons.nfree)
        vector_free(&prp->chancons);

    // Unlink the credential
    if (prp->cred) {
        cred_set(&prp->cred, NULL);
    }

    // undo all session stuff
    if (prp->session && atomic_sub_value(&prp->session->links, 1) == 1) {
        _sfree(prp->session, sizeof *prp->session);
    }
    prp->session = 0;

    // Unlink the limits
    if (prp->limits && --prp->limits->links == 0) {
        LINK1_REM(limits_list, prp->limits, tLimits);
        object_free(NULL, &limits_souls, prp->limits);
    }

    if (prp->limits && prp->limits->links == ~0U)
        crash();
    if (prp->pid)
        crash();
    if (prp->cred)
        crash();
    if (prp->alarm)
        crash();
    if (prp->nfds)
        crash();
    if (prp->chancons.vector) {
        kprintf("ZOMBIE BUG: pid had chancons.vector nentries=%d nfree=%d\n",
                prp->chancons.nentries, prp->chancons.nfree);
        vector_free(&prp->chancons);
    }
    if (prp->fdcons.vector) {
        kprintf("ZOMBIE BUG: pid had fdcons.vector nentries=%d nfree=%d\n",
                prp->fdcons.nentries, prp->fdcons.nfree);
        vector_free(&prp->fdcons);
    }
    if (prp->threads.vector) {
        kprintf("ZOMBIE BUG: pid had threads.vector nentries=%d nfree=%d\n",
                prp->threads.nentries, prp->threads.nfree);
        vector_free(&prp->threads);
    }
    if (prp->timers.vector) {
        kprintf("ZOMBIE BUG: pid had timers.vector=%p nentries=%d nfree=%d\n",
                (void *)prp->timers.vector, prp->timers.nentries, prp->timers.nfree);
        vector_free(&prp->timers);  /* force free to avoid leak, but investigate */
    }
    if (prp->memory) {
        kprintf("BUG: process %d still has non-freed memory\n", prp->pid);
        crash();
    }
    if (prp->join_queue)
        crash();
//  if(prp->session)            crash();
    if (prp->debugger)
        crash();
    if (prp->lock)
        crash();
    if (prp->num_active_threads)
        crash();
    if (prp->vfork_info)
        crash();
// FIX ME - this is not NULL now ... why?   if(prp->rsrc_list)          crash();
    if (prp->conf_table)
        crash();

    // Unlink from parent
    parent = prp->parent;
    --parent->num_processes;
    if (prp == parent->child) {
        parent->child = prp->sibling;
    } else {
        for (parent = parent->child; parent; parent = parent->sibling) {
            if (parent->sibling == prp) {
                parent->sibling = prp->sibling;
                break;
            }
        }
    }

    //Keep pids as positive numbers
    pid_unique = (pid_unique + (PID_MASK + 1)) & INT_MAX;

    object_free(NULL, &process_souls, prp);
    SETKSTATUS(act, 1);
}

int ProcessDestroy(pid_t pid)
{
    return (int)(__Ring0(kerext_process_destroy, (void *)(uintptr_t) pid));
}

/*
 * Detach all connections (fd and side-channel) for a process.
 * Used by the termer to clean up a failed-loading process directly
 * from the pool thread, without needing a terminator thread.
 * Must be called at kernel level (__Ring0).
 */
static void kerext_process_close_cons(void *data)
{
    pid_t pid = (pid_t)(uintptr_t)data;
    tThread *act = get_active_thread(get_cpunum());
    tProcess *prp;
    tConnect *cop;
    unsigned i;

    lock_kernel();

    if (!(prp = vector_lookup(&process_vector, PINDEX(pid)))) {
        kererr(act, ESRCH);
        return;
    }

    /* Detach side-channel connections (chancons vector) */
    for (i = 0; i < prp->chancons.nentries; ++i) {
        cop = VECP(cop, &prp->chancons, i);
        if (cop == NULL || cop->type != TYPE_CONNECTION)
            continue;
        vector_rem(&prp->chancons, i);
        if (cop->links > 0) {
            if (--cop->links == 0)
                connect_detach(cop, act->real_priority);
            prp->nfds--;
        } else {
            object_free(prp, &connect_souls, cop);
        }
    }

    /* Detach fd connections (fdcons vector) */
    for (i = 0; i < prp->fdcons.nentries; ++i) {
        cop = VECP(cop, &prp->fdcons, i);
        if (cop == NULL || cop->type != TYPE_CONNECTION)
            continue;
        vector_rem(&prp->fdcons, i);
        if (cop->links > 0) {
            if (--cop->links == 0)
                connect_detach(cop, act->real_priority);
            prp->nfds--;
        } else {
            object_free(prp, &connect_souls, cop);
        }
    }

    SETKSTATUS(act, 0);
}

int ProcessCloseConnections(pid_t pid)
{
    return (int)(__Ring0(kerext_process_close_cons, (void *)(uintptr_t)pid));
}

struct kerargs_process_restore {
    int rcvid;
    struct _thread_local_storage *tsp;
    void *frame;
    void *frame_base;
    unsigned frame_size;
};

static void kerext_process_restore(void *data)
{
    struct kerargs_process_restore *kap = data;
    tThread *thp;

    if (!(lookup_rcvid(0, kap->rcvid, &thp)) || thp->state != STATE_REPLY) {
        return;
    }
    *thp->un.lcl.tls = *kap->tsp;
    memcpy(kap->frame_base, kap->frame, kap->frame_size);
}

void
ProcessRestore(int rcvid, struct _thread_local_storage *tsp, void *frame, void *frame_base,
               unsigned frame_size)
{
    struct kerargs_process_restore data;

    data.rcvid = rcvid;
    data.tsp = tsp;
    data.frame = frame;
    data.frame_base = frame_base;
    data.frame_size = frame_size;
    __Ring0(kerext_process_restore, &data);
}


struct kerargs_process_startup {
    pid_t pid;
    int start;
};

static void kerext_process_startup(void *data)
{
    struct kerargs_process_startup *kap = data;
    tThread *act = get_active_thread(get_cpunum());
    tProcess *prp;
    struct _cred_info info;
    void *lcp;

    if ((prp = lookup_pid(kap->pid)) == NULL || (prp->flags & QRV_FLG_PROC_LOADING) == 0) {
        kererr(act, ESRCH);
        return;
    }

    lcp = prp->lcp;

    if (kap->start) {
        int status;
        uintptr_t start_ip;
        tThread *thp;

        status = procmgr.process_start ? procmgr.process_start(prp, &start_ip) : ENOSYS;
        if (status != EOK) {
            kererr(act, status);
            return;
        }

        lock_kernel();

        info = prp->cred->info;
        info.suid = info.euid;
        info.sgid = info.egid;
        cred_set(&prp->cred, &info);
        thp = prp->valid_thp;
        DBGOUT("ProcessStartup: pid=%d thp=%p tid=%u runcpu=%d state=%u\n",
               prp->pid, thp, thp ? thp->tid : ~0U,
               thp ? (int)thp->runcpu : -1, thp ? thp->state : 0);
        DBGOUT("ProcessStartup: start_ip=%p initial_sp=%p old_KIP=%p old_KSP=%p\n",
               (void *)start_ip, (void *)prp->initial_sp,
               thp ? (void *)KIP(thp) : NULL, thp ? (void *)KSP(thp) : NULL);
        if (!(prp->flags & QRV_FLG_PROC_FORKED)) {
            SETKIP_FUNC(thp, start_ip);
            SETKSP(thp, prp->initial_sp);
            DBGOUT("ProcessStartup: new_KIP=%p new_KSP=%p\n",
                   (void *)KIP(thp), (void *)KSP(thp));
        }
        cpu_thread_enter_umode(thp);
        _TRACE_NOARGS(thp);

        /* @@@ This should be examined in more detail later!!! */
        prp->boundary_addr =
            WITHIN_BOUNDARY(prp->initial_sp, prp->initial_sp,
                           user_boundary_addr) ? user_boundary_addr : VM_KERN_SPACE_BOUNDARY;
        prp->flags &= ~(QRV_FLG_PROC_LOADING | QRV_FLG_PROC_RING0);
        prp->lcp = 0;
        _TRACE_PR_EMIT_CREATE_NAME(prp);
    }

    lock_kernel();
    SETKSTATUS(act, lcp);
}

void *ProcessStartup(pid_t pid, int start)
{
    struct kerargs_process_startup data;

    data.pid = pid;
    data.start = start;
    return (void *) __Ring0(kerext_process_startup, &data);
}


struct kerargs_process_exec {
    void *lcp;
    int *prcvid;
    int rcvid;
    pid_t ppid;
};

static void kerext_process_exec(void *data)
{
    struct kerargs_process_exec *kap = data;
    tThread *act = get_active_thread(get_cpunum());
    tThread *thp;
    tConnect *cop;
    tProcess *child, *prp;

    // Do the lookup through the child
    if (!(cop = lookup_rcvid(NULL, kap->rcvid, &thp)) || thp->state != STATE_REPLY
        || thp->blocked_on != cop) {
        kererr(act, ESRCH);
        return;
    }

    child = thp->process;
    prp = child->parent;

    if (prp->pid != kap->ppid || !prp->valid_thp) {
        kererr(act, ESRCH);
        return;
    }

    lock_kernel();

    if (prp->lcp) {
        // make exec safe for multithreaded process
        kererr(act, EBUSY);
        return;
    }

    /* @@@ Need to copy pending signals! */
    if (child->lcp != kap->lcp) {
        // Should never happen
        crash();
    }
    child->lcp = NULL;

    /*
     * Both masks are propagated as is across exec() (replacement
     * vs parent / child relationship).  Stash them both here to
     * propagate them properly when we finally do the proc_start()
     * which looks at the thread prcvid will point to.
     */
    thp->runmask = prp->valid_thp->runmask;
    thp->default_runmask = prp->valid_thp->default_runmask;

    /* No need to force ready this thread, since we're going to reply to it in procmgr_spawn */
    prp->lcp = kap->lcp;
    *kap->prcvid = kap->rcvid;
    thread_destroyall(prp->valid_thp);
    SETKSTATUS(act, 0);
}

int ProcessExec(void *lcp, int *prcvid, int rcvid, int ppid)
{
    struct kerargs_process_exec data;

    data.lcp = lcp;
    data.prcvid = prcvid;
    data.rcvid = rcvid;
    data.ppid = ppid;
    return (int)(__Ring0(kerext_process_exec, &data));
}


static void process_swap(tProcess * child)
{
    tProcess *prp, **pprp;
    tProcess *parent = child->parent;

    if ((prp = child->parent = parent->parent)) {
        for (pprp = &prp->child; (prp = *pprp); pprp = &prp->sibling) {
            if (prp == parent) {
                *pprp = child;
                break;
            }
        }
    }
    parent->parent = child;
    prp = parent->sibling;
    parent->sibling = child->sibling;
    child->sibling = prp;
    for (pprp = &parent->child; (prp = *pprp); pprp = &prp->sibling) {
        if (prp == child) {
            *pprp = parent;
            prp = parent;
        } else {
            prp->parent = child;
        }
    }
    *pprp = child->child;
    child->child = parent->child;
    parent->child = 0;
    child->num_processes = parent->num_processes;
    parent->num_processes = 0;
}


struct kerargs_process_swap {
    tProcess *parent;
    tProcess *child;
};

static void kerext_process_swap(void *data)
{
    struct kerargs_process_swap *kap = data;
    tProcess *parent = kap->parent;
    tProcess *child = kap->child;
    tConnect *proc_cop;
    pid_t pid;
    int i;
    tDebug *swap;

    lock_kernel();

    /* Swap process containers */
    process_vector.vector[PINDEX(parent->pid)] = child;
    process_vector.vector[PINDEX(child->pid)] = parent;

    if (child->parent != parent)
        crash();
    process_swap(child);

    pid = parent->pid;
    parent->pid = child->pid;
    child->pid = pid;

    if (parent->ocb_list || child->ocb_list) {
        void *ocb_list;

        ocb_list = parent->ocb_list;
        parent->ocb_list = child->ocb_list;
        child->ocb_list = ocb_list;
    }

    if (parent->alarm) {
        tTimer *alarm = parent->alarm;

        parent->alarm = 0;
        alarm->thread = child->valid_thp;
        child->alarm = alarm;
    }

    /* Flags to inherit */
#define FLAGS	(QRV_FLG_PROC_WAITINFO | \
				QRV_FLG_PROC_WAITDONE | \
				QRV_FLG_PROC_SLEADER | \
				QRV_FLG_PROC_ORPHAN_PGRP | \
				QRV_FLG_PROC_NOCLDSTOP | \
				QRV_FLG_PROC_PTRACED | \
				QRV_FLG_PROC_NOZOMBIE)
    i = (int)parent->flags;
    parent->flags = (parent->flags & ~FLAGS) | (child->flags & FLAGS);
    child->flags = (child->flags & ~FLAGS) | ((unsigned)i & FLAGS);
#undef FLAGS

    // Find the child's connection to proc (It's always the first chancon entry)
    proc_cop = vector_lookup(&child->chancons, SYSMGR_COID & ~QRV_SIDE_CHANNEL);

#ifndef NDEBUG
    // There should be two links, One from the Send() and one from the ConnectAttach()
    if (!proc_cop || !proc_cop->channel || proc_cop->links != 2)
        crash();
    if (proc_cop->un.lcl.pid != SYSMGR_PID || proc_cop->un.lcl.chid != SYSMGR_CHID)
        crash();
    if (parent->chancons.nentries != parent->chancons.nfree)
        crash();
    if (child->chancons.nentries != child->chancons.nfree + 1)
        crash();
    if (child->fdcons.nentries != child->fdcons.nfree)
        crash();
#endif

    for (i = 0; i < parent->fdcons.nentries; ++i) {
        tConnect *cop;

        if ((cop = vector_rem(&parent->fdcons, (unsigned)i))) {
            if (vector_add(&child->fdcons, cop, (unsigned)i) != (unsigned)i) {
                crash();
            }

            parent->nfds--;
            child->nfds++;

            cop->process = child;

            // Check if this connects to proc's channel, if so, share it...
            if (proc_cop && cop->channel == proc_cop->channel) {
                vector_rem(&child->chancons, SYSMGR_COID & ~QRV_SIDE_CHANNEL);
                vector_add(&child->chancons, cop, SYSMGR_COID & ~QRV_SIDE_CHANNEL);
                cop->links++;
                proc_cop->links--;
                proc_cop = 0;
            }
        }
    }

    swap = child->debugger;
    if ((swap != NULL) && (swap->process == child)) {
        swap->process = parent;
    }
    swap = parent->debugger;
    if ((swap != NULL) && (swap->process == parent)) {
        swap->process = child;
    }
    parent->debugger = child->debugger;
    child->debugger = swap;

    SETKSTATUS(get_active_thread(get_cpunum()), 0);
}

int ProcessSwap(tProcess * parent, tProcess * child)
{
    struct kerargs_process_swap data;

    data.parent = parent;
    data.child = child;
    return (int)(__Ring0(kerext_process_swap, &data));
}


void rdecl set_safe_aspace(unsigned cpu)
{
    //The address space that aspaces_prp[cpu] is pointing at is going away.
    //Point things at someplace safe.
    memmgr.aspace(sysmgr_prp, &aspaces_prp[cpu]);
}



struct kerargs_process_shutdown {
    tProcess *prp;
    int exec;
    int tlb_safe_cpu;
};

static void kerext_process_shutdown(void *data)
{
    struct kerargs_process_shutdown *args = data;
    tProcess *prp = args->prp;
    tThread *act = get_active_thread(get_cpunum());
    /* tSigTable removed — signals eliminated */
    int tid;
    unsigned i;
    int try_again;

    lock_kernel();
    if (prp == NULL) {
        prp = act->process;
    }

    if (prp->memory) {
        // Make sure no threads reference the aspace before it's removed
        for (tid = 0; tid < prp->threads.nentries; tid++) {
            tThread *thp;

            if (VECP(thp, &prp->threads, tid)) {
                thp->aspace_prp = 0;
            }
        }

        try_again = 0;
        {
            extern unsigned hart_ids[];
            for (int _hi = 0; _hi < num_processors; ++_hi) {
                i = hart_ids[_hi];
                tProcess *prp0;

                /* On RISC-V 64-bit, pointer loads are atomic — no need
                 * for the interrupt-window check that original QNX used
                 * for architectures with non-atomic pointer reads.
                 * The INKERNEL_INTRMASK check is counterproductive with
                 * the interrupt nesting counter: timer interrupts on
                 * other CPUs set byte 0 system-wide, causing this to
                 * always retry on SMP. */
                prp0 = *((tProcess * volatile *) &aspaces_prp[i]);

                if (prp == prp0) {
                    if (i == get_cpunum()) {
                        set_safe_aspace(i);
                    } else {
                        /*
                         * Remote hart is still pointing at the dying
                         * aspace.  We MUST get it to swap to the
                         * sysmgr aspace before we free prp->memory
                         * below: once the dying pgdir PA is returned
                         * to pa_alloc, the next caller (e.g.
                         * loader_elf mapping an ELF segment) will
                         * write module bytes over it, and the remote
                         * hart's stale SATP will walk those bytes as
                         * PTEs on the very next TLB miss — infinite
                         * double-fault in trap.S trying to save
                         * registers to a now-unmapped kernel stack.
                         *
                         * IPI_TLB_SAFE's handler calls
                         * set_safe_aspace(cpu) on the remote hart,
                         * which atomically updates both aspaces_prp[i]
                         * AND the SATP CSR via memmgr.aspace().  Mark
                         * try_again so we return EAGAIN and retry the
                         * kercall — on the retry, aspaces_prp[i] will
                         * have been updated to sysmgr_prp (IPI has
                         * landed), the equality check skips this
                         * branch, and shutdown proceeds safely.
                         */
                        args->tlb_safe_cpu = (int)i;
                        SENDIPI((unsigned)i, IPI_TLB_SAFE);
                        try_again = 1;
                    }
                }
            }
        }
        if (try_again) {
            //Another CPU is pointing at this address space. We've sent
            //an IPI to get it to point at a safe entry (the process manager's),
            //but we have to wait until it's been processed before we can
            //destroy this address space.
            kererr(act, EAGAIN);
            return;
        }

        if (prp->flags & QRV_FLG_PROC_VFORKED) {
            // We're shutting down a vfork'd process. Don't free the
            // aspace, the parent process is still using it.
            prp->memory = NULL;
        } else {
            memmgr.mdestroy(prp);
        }

        if (prp->memory || aspaces_prp[get_cpunum()] == prp) {
            crash();
        }
        SETKSTATUS(act, 0);
        return;
    }

    // Check for guardian
    if (prp->guardian
        && (prp->guardian->flags & (QRV_FLG_PROC_LOADING | QRV_FLG_PROC_TERMING | QRV_FLG_PROC_ZOMBIE)) == 0) {
        process_swap(prp->guardian);
        prp->guardian = 0;
    }

    if (prp == act->process) {
        if (!args->exec) {
            /* Notify parent that spawned process terminated (replaces SIGCHLD) */
            if (!(prp->flags & QRV_FLG_PROC_NOZOMBIE)) {
                pulse_notify_proc_terminated(prp->parent, prp);
            }
            prp->siginfo.si_signo = SIGCHLD;
        }
        actives_prp[get_cpunum()] = sysmgr_prp;
        thread_destroyall(act);
    } else {
        SETKSTATUS(act, prp->siginfo.si_status);
    }
}

int ProcessShutdown(tProcess * prp, int exec)
{
    struct kerargs_process_shutdown data;
    int r;

    data.prp = prp;
    data.exec = exec;
    data.tlb_safe_cpu = -1;
    r = (int)__Ring0(kerext_process_shutdown, &data);
    /*
     * kererr() sets SETKSTATUS(thp, -err), so __Ring0 returns
     * -errno (e.g. -EAGAIN = -11).  Convert to the -1 + errno
     * convention that callers expect.
     */
    if (r < 0) {
        errno = -r;
        r = -1;
    }
#if CONFIG_PROCESSORS_MAX > 1
    if ((r == -1) && (data.tlb_safe_cpu >= 0)) {
#ifndef NDEBUG
        unsigned loop;
#define 	DBG_LOOP_SET()	(loop = 0)
#define		DBG_LOOP_CHK()	if(++loop == 0) crash()
#else
#define 	DBG_LOOP_SET()
#define		DBG_LOOP_CHK()
#endif
        /*
         * The memory barriers below will translate into bus synchronizing opcodes
         * to give the other processor a chance to acquire the cacheline and
         * make progress.
         *
         * Do not delete: this will cause the PPC SMP kernel to livelock.
         */
        // Pause outside the kernel until the TLB safe operation has
        // been done (acknowledged, anyway).
        DBG_LOOP_SET();
        do {
            DBG_LOOP_CHK();
            MEM_BARRIER_RW();
        } while (ipicmds[data.tlb_safe_cpu] & IPI_TLB_SAFE);

        DBG_LOOP_SET();
        do {
            tThread *thp;

            DBG_LOOP_CHK();
            MEM_BARRIER_RW();
            thp = get_active_thread((unsigned)data.tlb_safe_cpu);
            if (thp == NULL)
                break;
        } while (get_active_thread((unsigned)data.tlb_safe_cpu)->flags & QRV_ITF_MSG_DELIVERY);
    }
#endif
    return (r);
}


struct kerargs_thread_tls {
    struct _thread_local_storage *tls;
    uintptr_t stackaddr;
    size_t stacksize;
    size_t guardsize;
    uintptr_t esp;
};

void kerext_thread_tls(void *data)
{
    struct kerargs_thread_tls *kap = data;
    tThread *act = get_active_thread(get_cpunum());

    if (kap->esp) {
        struct _thread_local_storage *tsp;

        tsp =
            (struct _thread_local_storage *) ((kap->esp & ~(STACK_ALIGNMENT - 1)) -
                                              sizeof *act->un.lcl.tls);
        // Make sure this occurs in prolog so a page fault can occur
        *tsp = *act->un.lcl.tls;
        lock_kernel();
        kap->tls = tsp;
        if (act->un.lcl.tls->__errptr == &act->un.lcl.tls->__errval) {
            kap->tls->__errptr = &kap->tls->__errval;
        }
    }
    lock_kernel();
    if (kap->tls) {
        act->un.lcl.tls = kap->tls;
    }

    act->un.lcl.stackaddr = (void *) kap->stackaddr;
    act->un.lcl.tls->__stackaddr = (uint8_t *) act->un.lcl.stackaddr + kap->guardsize;
    act->un.lcl.stacksize = kap->stacksize;

    SETKSTATUS(act, kap->tls);
}

struct _thread_local_storage *ThreadTLS(struct _thread_local_storage *tls, uintptr_t stackaddr,
                                        size_t stacksize, size_t guardsize, uintptr_t esp)
{
    struct kerargs_thread_tls data;

    data.tls = tls;
    data.stackaddr = stackaddr;
    data.stacksize = stacksize;
    data.guardsize = guardsize;
    data.esp = esp;
    return (struct _thread_local_storage *) __Ring0(kerext_thread_tls, &data);
}


uintptr_t GetSp(tThread * thp)
{
    return KSP(thp);
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(GetSp);
EXPORT_SYMBOL(ProcessCreate);
EXPORT_SYMBOL(ProcessDestroy);
EXPORT_SYMBOL(ProcessDestroyAll);
EXPORT_SYMBOL(ProcessCloseConnections);
EXPORT_SYMBOL(ProcessExec);
EXPORT_SYMBOL(ProcessRestore);
EXPORT_SYMBOL(ProcessShutdown);
EXPORT_SYMBOL(ProcessStartup);
EXPORT_SYMBOL(ProcessSwap);
EXPORT_SYMBOL(ThreadTLS);
#endif
