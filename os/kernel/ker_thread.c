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

int kdecl ker_thread_create(tThread * act, struct kerargs_thread_create *kap)
{
    tProcess *prp;
    struct sigevent event;

    // Verify the process to create the thread in exists.
    if (!(prp = (kap->pid ? lookup_pid(kap->pid) : act->process))) {
        return ESRCH;
    }

    if (prp != act->process && act->process->pid != SYSMGR_PID) {
        return EPERM;
    }
    // check that we're not exceed any imposed limits
    if (prp->num_active_threads >= prp->rlimit_vals_soft[RLIMIT_NTHR]) {
        return EINVAL;          // is this the right error code?
    }
    // Make a local copy before locking the kernel so we won't fault latter.
    if (kap->attr) {
        RD_VERIFY_PTR(act, kap->attr, sizeof *kap->attr);
        RD_PROBE_INT(act, kap->attr, sizeof *kap->attr / sizeof(int));
    }
    event.sigev_notify_attributes = kap->attr;
    event.sigev_notify_function = kap->func;
    event.sigev_value.sival_ptr = kap->arg;

    lock_kernel();

    return thread_create(act, prp, &event, THREAD_CREATE_BLOCK_FLAG);
}

static void create_sigchld(tProcess * prp, int status)
{
    uint64_t runtime;
    uint64_t systime;

    if ((prp->flags & QRV_FLG_PROC_NOZOMBIE) && !(prp->flags & QRV_FLG_PROC_LOADING)) {
        return;                 /* daemon, not change exit status */
    }

    do {
        runtime = prp->running_time;
    } while (runtime != prp->running_time);
    do {
        systime = prp->system_time;
    } while (systime != prp->system_time);
    prp->siginfo.si_utime = (runtime - systime) / (QRV_BILLION / clk_tck);
    prp->siginfo.si_stime = systime / (QRV_BILLION / clk_tck);
    prp->siginfo.si_status = status;
    prp->siginfo.si_signo = SIGCHLD;
    prp->siginfo.si_code = CLD_EXITED;
    prp->siginfo.si_pid = prp->pid;
}

int kdecl ker_thread_destroy(tThread * act, struct kerargs_thread_destroy *kap)
{
    tThread *thp;
    tProcess *prp = act->process;

    /*
     * ThreadDestroy(-1) is no longer valid.  Process exit goes through
     * _PROC_EXIT message to procmgr.  Catch any stale callers.
     */
    if (kap->tid == -1) {
        kprintf("FATAL: ThreadDestroy(-1) called by pid=%d tid=%d\n",
                prp->pid, act->tid);
        crash_halt("ThreadDestroy(-1) is invalid — use _exit() / _PROC_EXIT");
    }

    if ((int) kap->priority > 0 && (int) kap->priority <= NUM_PRI - 1) {
        prp->terming_priority = (uint8_t) kap->priority;
    } else {
        prp->terming_priority = act->priority;
    }

    // Verify the target thread exists.
    if (kap->tid != -1) {
        thp = kap->tid ? vector_lookup(&prp->threads, (unsigned)(kap->tid - 1)) : act;
        if (thp == NULL) {
            return ESRCH;
        }
        lock_kernel();

        // A single thread exit may result in the last thread going away in
        // which case the process gets a zero exit status.
        if (prp->num_active_threads > 1 || (prp->threads.nentries - 1 == prp->threads.nfree)) {
            create_sigchld(prp, 0);
            thp->status = kap->status;
            thread_destroy(thp);
            return EOK;
        }
        // To get here, this must be the last thread and we have zombies
        // which need to be purged. This is handled by the multi-code below.
    }
    // We are going to take out all threads.
    lock_kernel();
    create_sigchld(prp, (int)(intptr_t) kap->status);

    // We force the caller to kill all its sibling threads.
    thread_destroyall(act);
    return ENOERROR;
}


int kdecl ker_thread_destroyall(tThread * act, struct kerargs_null *kap)
{
    int tid;
    tThread *thp;
    tProcess *prp = act->process;

    lock_kernel();
    /*
     * If ONLYME is set, thp->status was must be set before setting KILLSELF.
     * If there is only one thread left, cleanup any zombies (for race condition
     * in stack de-allocation)
     */
    if ((act->flags & QRV_FLG_THR_ONLYME) == 0 || prp->num_active_threads == 1) {
        int killed = 0;
        for (tid = 0; tid < prp->threads.nentries; ++tid) {
            if ((thp = VECP2(thp, &prp->threads, tid)) && thp != act &&
                !(prp->pid == SYSMGR_PID && thp->tid < num_processors)) {
                thp->flags |= (QRV_FLG_THR_DETACHED | QRV_FLG_THR_KILLSELF);
                thp->status = 0;
                thread_destroy(thp);
                act->flags &= ~QRV_FLG_THR_ONLYME;
                killed++;
                KER_PREEMPT(act, ENOERROR);
            }
        }
        kprintf("DESTROYALL: pid=%d act_tid=%d killed=%d remaining=%u\n",
                prp->pid, act->tid, killed, prp->num_active_threads);
        act->flags |= QRV_FLG_THR_DETACHED;
        act->status = 0;
    }

    thread_destroy(act);
    return ENOERROR;
}


int kdecl ker_thread_detach(tThread * act, struct kerargs_thread_detach *kap)
{
    tThread *thp;

    // Verify the specified thread exists.
    if ((thp = (kap->tid ? vector_lookup2(&act->process->threads, (unsigned)(kap->tid - 1)) : act)) == NULL) {
        return ESRCH;
    }

    if (thp->flags & QRV_FLG_THR_DETACHED) {
        return EINVAL;
    }

    lock_kernel();

    // If anyone was waiting to join on me wake them up with an error
    if (thp->join) {
        force_ready(thp->join, EINVAL);
        thp->join = NULL;
    }
    thp->flags |= QRV_FLG_THR_DETACHED;

    if (thp->state == STATE_DEAD) {
        thp->status = 0;
        thread_destroy(thp);
    }

    return EOK;
}


int kdecl ker_thread_join(tThread * act, struct kerargs_thread_join *kap)
{
    tThread *thp;
    unsigned tls_flags;

    // Verify the specified thread exists.
    if ((thp = vector_lookup2(&act->process->threads, (unsigned)(kap->tid - 1))) == NULL) {
        return ESRCH;
    }
    // It is invalid to join a detached thread.
    if (thp->flags & QRV_FLG_THR_DETACHED) {
        return EINVAL;
    }
    // It is invalid to join a thread which is already being joined.
    if (thp->join) {
        return EBUSY;
    }
    // It is invalid to join to yourself.
    if (thp == act) {
        return EDEADLK;
    }

    if (kap->status) {
        WR_VERIFY_PTR(act, kap->status, sizeof(*kap->status));
        WR_PROBE_OPT(act, kap->status, 1);
    }
    // If the thread is not dead and waiting we block on it.
    if (thp->state != STATE_DEAD) {
        tls_flags = TLS_FLAGS_SAFE(act);

        lock_kernel();
        if (IMTO(act, STATE_JOIN)) {
            return ETIMEDOUT;
        }

        if (PENDCAN(tls_flags)) {
            SETKIP_FUNC(act, act->process->canstub);
            return ENOERROR;
        }

        act->state = STATE_JOIN;
        _TRACE_TH_EMIT_STATE(act, JOIN);
        block();
        act->blocked_on = thp;
        act->args.jo.statusptr = kap->status;
        thp->join = act;
        return ENOERROR;
    }
    // Return thread exit status to caller.
    if (kap->status) {
        *kap->status = thp->status;
    }
    lock_kernel();

    act->timeout_flags = 0;
    thp->flags |= QRV_FLG_THR_DETACHED;
    thp->status = 0;
    thread_destroy(thp);

    return EOK;
}


int kdecl ker_thread_cancel(tThread * act, struct kerargs_thread_cancel *kap)
{
    tThread *thp;

    // If tid == 0 then we simply save the cancel stub.
    if (kap->tid == 0) {
        lock_kernel();
        act->process->canstub = kap->canstub;
        return EOK;
    }
    // Verify the specified thread exists.
    if ((thp = vector_lookup(&act->process->threads, (unsigned)(kap->tid - 1))) == NULL) {
        return ESRCH;
    }
    // Check for WAAA as stack (where tls is usually located) may not
    // have a stack yet.
    if (!(thp->flags & QRV_FLG_THR_WAAA)) {
        atomic_set(&thp->un.lcl.tls->__flags, PTHREAD_CANCEL_PENDING);
    }

    lock_kernel();

    thp->process->canstub = kap->canstub;

    // If cancelation is enabled and we are blocked, force thread ready
    // at address of cancelation handler.
    // We also make thread birth a cancellation point.
    if ((thp->flags & QRV_FLG_THR_WAAA) ||
        ((thp->un.lcl.tls->__flags & PTHREAD_CANCEL_DISABLE) == 0 &&
         (STATE_CANCELABLE(thp) || (thp->un.lcl.tls->__flags & PTHREAD_CANCEL_ASYNCHRONOUS)))) {
        force_ready(thp, EINTR);
        thread_cancel(thp);
    }

    return EOK;
}


int kdecl ker_thread_ctl(tThread * act, struct kerargs_thread_ctl *kap)
{
    return kerop_thread_ctl(act, act, kap);
}

#define RMSK_MAX 1
int kerop_thread_ctl(tThread * act, tThread * op, struct kerargs_thread_ctl *kap)
{
    int prev;
    unsigned new[RMSK_MAX], inherit[RMSK_MAX], *uintp;
    int r, set_inherit, set_rmask;
    unsigned num;
    struct _thread_name *tn;
    struct _thread_runmask *tr;
    char *prev_name;
    size_t prev_name_len;
#if RMSK_MAX > 1
    int lastmask;
#endif

    lock_kernel();

    /* Give the vendor extension a chance to take first dibs */
    if (kerop_thread_ctl_hook != NULL) {
        r = kerop_thread_ctl_hook(act, op, kap);
        if (r != ENOSYS) {
            return r;
        }
    }

    switch (kap->cmd) {
    case QRV_TCTL_IO:
        if (act != op)
            return ENOTSUP;

        if (!kerisroot(act))
            return ENOERROR;
        /* QRV has no demand paging — all memory is already locked */
        cpu_thread_priv(act);
        act->flags |= QRV_FLG_THR_IOPRIV;
        break;

    case QRV_TCTL_ONE_THREAD_HOLD:
        if (!stop_one_thread(op->process, (int)(intptr_t) kap->data - 1, QRV_FLG_THR_THREADS_HOLD, 0)) {
            return ESRCH;
        }
        op->flags &= ~(QRV_FLG_THR_TO_BE_STOPPED | QRV_FLG_THR_THREADS_HOLD);
        break;

    case QRV_TCTL_THREADS_HOLD:
        stop_threads(op->process, QRV_FLG_THR_THREADS_HOLD, 0);
        op->flags &= ~(QRV_FLG_THR_TO_BE_STOPPED | QRV_FLG_THR_THREADS_HOLD);
        break;

    case QRV_TCTL_ONE_THREAD_CONT:
        if (!cont_one_thread(op->process, (int)(intptr_t) kap->data - 1, QRV_FLG_THR_THREADS_HOLD)) {
            return ESRCH;
        }
        break;

    case QRV_TCTL_THREADS_CONT:
        cont_threads(op->process, QRV_FLG_THR_THREADS_HOLD);
        break;

    case QRV_TCTL_RUNMASK:
        if (set_runmask(op, (unsigned)(uintptr_t) kap->data) != 0) {
            return ENOERROR;
        }
        break;
    case QRV_TCTL_RUNMASK_GET_AND_SET_INHERIT:
        unlock_kernel();

        num = RMSK_SIZE(num_processors);
#ifndef NDEBUG
        if (num > RMSK_MAX)
            crash();
#endif

        /*
         * We read all members of *tr below before
         * locking so don't need to RD_PROBE_INT().
         */
        RD_VERIFY_PTR(act, kap->data, sizeof(struct _thread_runmask) + 2 * num * sizeof(unsigned));
        tr = (struct _thread_runmask *) kap->data;

        /*
         * We force them to initialize tr->num with RMSK_SIZE().
         * This is so there's no ambiguity as to how many bits
         * are valid and / or where the second array starts on
         * return.  This could occur if they were to pass in a
         * large tr->size.
         */
        if (tr->size != num) {
            return EINVAL;
        }

        set_rmask = 0;
        set_inherit = 0;
        uintp = (unsigned *) (tr + 1);
#if RMSK_MAX > 1
/*
 * This will have to be propagated to / synced with other areas.
 * - Currently more error checking and validation is done up
 *   front here rather than other areas:
 * - This assumes we take the mask as is rather than an inverted
 *   copy.
 * - set_runmask()
 */
        /* TODO: large runmask support for >32 CPUs */
        memcpy(new, uintp, num * sizeof(unsigned));
        memset(new + num, 0x00, (RMSK_MAX - num) * sizeof(unsigned));
        uintp += num;
        memcpy(inherit, uintp, num * sizeof(unsigned));
        memset(inherit + num, 0x00, (RMSK_MAX - num) * sizeof(unsigned));

        for (r = 0; r < num - 1; r++) {
            if (new[r] != 0)
                set_rmask = 1;
            if (inherit[r] != 0)
                set_inherit = 1;
        }

        /* TODO: won't work if num_processors == 32 && r == 0 — most CPUs
         * mask the shift count to 0x1f, so shift of 32 becomes shift of 0. */
        lastmask = (1 << (num_processors - (r * __INT_BITS__))) - 1;

        if (set_rmask == 0 && new[r] != 0) {
            if ((new[r] & lastmask) == 0)
                return EINVAL;
            set_rmask = 1;
        }
        if (set_inherit == 0 && inherit[r] != 0) {
            if ((inherit[r] & lastmask) == 0)
                return EINVAL;
            set_inherit = 1;
        }
        new[r] &= lastmask;
        inherit[r] &= lastmask;
#else
        new[0] = *uintp;
        uintp++;
        inherit[0] = *uintp;

        if (inherit[0] != 0) {
            if ((inherit[0] & LEGAL_CPU_BITMASK) == 0) {
                return EINVAL;
            }
            set_inherit = 1;
        }

        /*
         * set_runmask() currently does the above
         * check on the mask proper.
         */
        if (new[0] != 0)
            set_rmask = 1;
#endif
        WR_VERIFY_PTR(act, kap->data, sizeof(struct _thread_runmask) + 2 * num * sizeof(unsigned));
        WR_PROBE_INT(act, kap->data, (int)(sizeof(struct _thread_runmask) / sizeof(int) + 2 * num));

        lock_kernel();
        tr->size = num;
        uintp = (unsigned *) (tr + 1);
#if RMSK_MAX > 1
        /* TODO: memcpy() out the current masks;
         * set_runmask() needs to handle larger sets. */
#else
        *uintp = (unsigned)(~op->runmask & LEGAL_CPU_BITMASK);
        uintp++;
        *uintp = (unsigned)(~op->default_runmask & LEGAL_CPU_BITMASK);
        if (set_rmask != 0 && set_runmask(op, new[0]) != 0) {
            return ENOERROR;
        }
        if (set_inherit)
            op->default_runmask = ~inherit[0];
#endif
        break;


    case QRV_TCTL_RUNMASK_GET_AND_SET:
        unlock_kernel();
        WR_VERIFY_PTR(act, kap->data, sizeof(unsigned));
        WR_PROBE_INT(act, kap->data, 1);
        new[0] = *(unsigned *) kap->data;
        lock_kernel();
        *(unsigned *) kap->data = (unsigned)(~op->runmask & LEGAL_CPU_BITMASK);
        if (new[0] != 0 && set_runmask(op, new[0]) != 0) {
            return ENOERROR;
        }
        break;
    case QRV_TCTL_ALIGN_FAULT:
        unlock_kernel();
        WR_VERIFY_PTR(act, kap->data, sizeof(int));
        WR_PROBE_INT(act, kap->data, 1);
        prev = (op->flags & QRV_FLG_THR_ALIGN_FAULT) ? 1 : -1;
        lock_kernel();
        if (*(int *) kap->data > 0) {
            op->flags |= QRV_FLG_THR_ALIGN_FAULT;
        } else if (*(int *) kap->data < 0) {
            op->flags &= ~QRV_FLG_THR_ALIGN_FAULT;
        }
        cpu_thread_align_fault(op);
        *(int *) kap->data = prev;
        break;

    case QRV_TCTL_NAME:
        unlock_kernel();

        RD_VERIFY_PTR(act, kap->data, sizeof(struct _thread_name));
        RD_PROBE_INT(act, kap->data, sizeof(struct _thread_name) / sizeof(int));
        tn = (struct _thread_name *) kap->data;
        if (tn->new_name_len > QRV_FLG_THREAD_NAME_MAX) {
            return E2BIG;
        }

        if (tn->name_buf_len < 0 || tn->new_name_len > tn->name_buf_len) {
            return EINVAL;
        }

        if (tn->new_name_len > 0) {
            RD_VERIFY_PTR(act, tn->name_buf, (size_t)tn->new_name_len);
            RD_PROBE_INT(act, tn->name_buf, (int)(((unsigned)tn->new_name_len + (sizeof(int) - 1)) / sizeof(int)));
        }
        if (tn->name_buf_len > 0) {
            WR_VERIFY_PTR(act, tn->name_buf, (size_t)tn->name_buf_len);
            WR_PROBE_INT(act, tn->name_buf, (int)(((unsigned)tn->name_buf_len + (sizeof(int) - 1)) / sizeof(int)));
        }
        lock_kernel();

        prev_name = op->name;
        prev_name_len = (op->name) ? strlen(op->name) + 1 : 0;

        //Setting a new name for the thread
        //NOTE: Due to the nature of the incoming/outgoing names we always re-allocate
        //a buffer here since otherwise we would have to allocate a temporary buffer
        //in order to be able to return the previous name to the user.  TODO: Investigate
        //a character by character copy to avoid allocations.
        if (tn->new_name_len >= 0) {
            if (tn->new_name_len >= THREAD_NAME_FIXED_SIZE) {
                op->name = _smalloc((unsigned)tn->new_name_len + 1);
            } else if (tn->new_name_len > 0) {
                op->name = object_alloc(op->process, &threadname_souls);
            } else {
                op->name = NULL;
            }

            if (op->name) {
                memcpy(op->name, tn->name_buf, (unsigned)tn->new_name_len);
                op->name[tn->new_name_len] = '\0';  //Force a null
            }

            _TRACE_TH_EMIT_NAME(op);
        }
        //Return the previous name (if setting) or the current name
        if (tn->name_buf_len > 0) {
            if (prev_name_len > tn->name_buf_len) {
                memcpy(tn->name_buf, prev_name, (unsigned)tn->name_buf_len - 1);
                tn->name_buf[tn->name_buf_len - 1] = '\0';
            } else if (prev_name_len) {
                memcpy(tn->name_buf, prev_name, prev_name_len);
            } else {
                tn->name_buf[0] = '\0'; //No name, return null string
            }
        }
        //Deallocate previous name if we changed it
        if (prev_name_len && prev_name != op->name) {
            if (prev_name_len >= THREAD_NAME_FIXED_SIZE) {
                _sfree(prev_name, prev_name_len);
            } else {
                object_free(op->process, &threadname_souls, prev_name);
            }
            prev_name = NULL;
        }
        break;

    case QRV_TCTL_PERFCOUNT:
    default:
        return EINVAL;
    }

    return EOK;
}
