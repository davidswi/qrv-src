/*
 * procmgr_exit.c — handle _PROC_EXIT message from a dying process.
 *
 * Called by the procmgr dispatch loop when a process sends _PROC_EXIT
 * (from _exit()).  The pool thread performs all cleanup directly —
 * no terminator thread is created in the dying process.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "externs.h"
#include <sys/procmsg.h>
#include "procmgr_internal.h"

/* kernel-internal: destroy with explicit process pointer */
extern int _channel_destroy(tProcess *prp, int chid);
extern int _timer_destroy(tProcess *prp, int id);
extern int _connect_detach(tProcess *prp, int coid);
extern void pril_rem(void *ph, void *d);

/* For delivering a pulse to a channel via __Ring0 */
struct kerext_pulse_args {
    tChannel *chp;
    int code;
    int value;
};

static void kerext_pulse_deliver(void *arg)
{
    struct kerext_pulse_args *kap = arg;
    pulse_deliver(kap->chp, 10, kap->code, (uintptr_t)kap->value, 0, 0);
}

static void kerext_exit_destroy_threads(void *arg)
{
    tProcess *prp = arg;
    int tid;
    tThread *thp;
    int destroyed = 0;

    /* First pass: destroy what we can */
    for (tid = 0; tid < prp->threads.nentries; ++tid) {
        if ((thp = vector_lookup2(&prp->threads, (unsigned)tid)) != NULL) {
            thp->flags |= QRV_FLG_THR_DETACHED;
            thread_destroy(thp);
            destroyed++;
        }
    }
    /* Second pass: thread_destroy can't handle STATE_REPLY/SEND
     * threads (force_ready returns NULL for these states).
     *
     * We must unlink the thread from whatever queue it's on before
     * setting STATE_DEAD, otherwise thread_destroy skips the unlink
     * and leaves a dangling pointer in the reply queue.
     *
     * chp->reply_queue is a LINK2 doubly-linked list (next.thread /
     * prev.thread, **NOT** a priority-ordered pril list): threads are
     * put there via LINKPRIL_BEG in ker_fastmsg.c / ker_message.c.
     * Removing via pril_rem() corrupts the list — pril_rem walks with
     * FLAG_HEAD/FLAG_TAIL semantics that reply_queue entries never
     * acquire — so we unlink inline here.
     *
     * Steps 3-8 may have already unlinked the thread (channel/connection
     * destroy). Check next.pril to detect whether the thread is still
     * on a pril queue. */
    for (tid = 0; tid < prp->threads.nentries; ++tid) {
        if ((thp = vector_lookup2(&prp->threads, (unsigned)tid)) != NULL) {
            if (thp->state == STATE_REPLY || thp->state == STATE_SEND) {
                if (thp->next.pril != NULL && thp->prev.pril != NULL) {
                    tConnect *cop = (tConnect *)thp->blocked_on;
                    if (cop && cop->channel) {
                        /* LINK2_REM on thp using next.thread / prev.thread */
                        if ((*thp->prev.thread = thp->next.thread) != NULL)
                            thp->next.thread->prev.thread = thp->prev.thread;
                        thp->next.thread = NULL;
                        thp->prev.thread = NULL;
                        --cop->links;
                    }
                }
            }
            if (thp->state != STATE_DEAD) {
                if (prp->num_active_threads > 0)
                    --prp->num_active_threads;
                thp->state = STATE_DEAD;
                thp->flags |= QRV_FLG_THR_DETACHED;
            }
            thread_destroy(thp);
        }
    }

    LOGF_T("procmgr_exit: pid=%d destroyed %d threads\n", prp->pid, destroyed);
}

struct kerext_destroy_args {
    tProcess *prp;
    int id;
    int result;
};

static void kerext_channel_destroy(void *arg)
{
    struct kerext_destroy_args *kap = arg;
    kap->result = _channel_destroy(kap->prp, kap->id);
}

static void kerext_timer_destroy(void *arg)
{
    struct kerext_destroy_args *kap = arg;
    kap->result = _timer_destroy(kap->prp, kap->id);
}

static void kerext_connect_detach(void *arg)
{
    struct kerext_destroy_args *kap = arg;
    kap->result = _connect_detach(kap->prp, kap->id);
}

int procmgr_exit(resmgr_context_t *ctp, union proc_msg_union *msg)
{
    struct _proc_exit *ep = (struct _proc_exit *)(void *)&msg->type;
    pid_t pid = ctp->info.pid;
    tProcess *prp;
    unsigned i;
    int woke = 0;
    struct kerext_destroy_args args;

    prp = proc_lock_pid(pid);
    if (prp == NULL) {
        kprintf("procmgr_exit: pid %d not found\n", pid);
        MsgError(ctp->rcvid, ESRCH);
        return _RESMGR_NOREPLY;
    }

    LOGF_T("procmgr_exit: pid=%d status=%d\n", pid, ep->status);

    /* Step 1: mark process as terminating */
    prp->flags |= QRV_FLG_PROC_TERMING;
    prp->flags |= QRV_FLG_PROC_DESTROYALL;
    prp->boundary_addr = VM_KERN_SPACE_BOUNDARY;
    prp->siginfo.si_signo = SIGCHLD;
    prp->siginfo.si_code = CLD_EXITED;
    prp->siginfo.si_status = ep->status;
    prp->siginfo.si_pid = pid;
    prp->flags |= QRV_FLG_PROC_WAITINFO;

    /* Step 2: destroy all threads */
    __Ring0(kerext_exit_destroy_threads, prp);

    /* Step 3: remove event notifications */
    procmgr_event_destroy(prp);

    /* Step 4: destroy all channels */
    i = -1U;
    tChannel *chp;
    while ((chp = QueryObject(_QUERY_PROCESS, (unsigned)pid,
                              _QUERY_PROCESS_CHANCONS, ++i, &i, 0, 0))) {
        if (chp->type == TYPE_CHANNEL) {
            args.prp = prp;
            args.id = (int)i;
            __Ring0(kerext_channel_destroy, &args);
        }
    }

    /* Step 5: destroy all timers */
    i = -1U;
    while (QueryObject(_QUERY_PROCESS, (unsigned)pid,
                       _QUERY_PROCESS_TIMERS, ++i, &i, 0, 0)) {
        args.prp = prp;
        args.id = (int)i;
        __Ring0(kerext_timer_destroy, &args);
    }

    /* Step 6: detach all FDs and side-channel connections */
    i = -1U;
    while (QueryObject(_QUERY_PROCESS, (unsigned)pid,
                       _QUERY_PROCESS_FDCONS, ++i, &i, 0, 0)) {
        args.prp = prp;
        args.id = (int)i;
        __Ring0(kerext_connect_detach, &args);
    }
    i = -1U;
    while ((chp = QueryObject(_QUERY_PROCESS, (unsigned)pid,
                              _QUERY_PROCESS_CHANCONS, ++i, &i, 0, 0))) {
        if (chp->type == TYPE_CONNECTION) {
            args.prp = prp;
            args.id = (int)(QRV_SIDE_CHANNEL | i);
            __Ring0(kerext_connect_detach, &args);
        }
    }

    /* Step 7: remove conf variables */
    sysmgr_conf_destroy(prp);

    /* Step 8: release resources */
    rsrcdbmgr_destroy_process(prp);

    /* Step 9: unmap all memory and first shutdown pass.
     * Must acquire the address-space write lock before munmap,
     * matching the locking protocol in pageman_munmap. */
    proc_unlock(prp);
    (void) proc_lock_pid(pid);
    if (prp->memory) {
        if (!(prp->flags & QRV_FLG_PROC_VFORKED)) {
            prp->pls = NULL;
            if (proc_wlock_adp(prp) != -1) {
                proc_lock_owner_mark(prp);
                memmgr.munmap(prp, 0, ~(size_t)0, 0);
                proc_unlock_adp(prp);
            }
        }
        proc_wlock_adp(sysmgr_prp);
        while (ProcessShutdown(prp, 0) == -1 && errno == EAGAIN) {
            /* retry */
        }
        proc_unlock_adp(sysmgr_prp);
    }
    proc_unlock(prp);

    /* Step 10: final shutdown.
     * ProcessShutdown returns EAGAIN if another CPU still has this
     * process's address space active (it sends an IPI and needs to
     * wait for acknowledgement).  Retry until it succeeds. */
    while (ProcessShutdown(prp, 0) == -1 && errno == EAGAIN)
        ;

    /* Step 11: detach pathmgr nodes and free debug name */
    if (prp->root) {
        pathmgr_node_detach(prp->root);
        prp->root = NULL;
    }
    if (prp->cwd) {
        pathmgr_node_detach(prp->cwd);
        prp->cwd = NULL;
    }
    if (prp->debug_name) {
        free(prp->debug_name);
        prp->debug_name = NULL;
    }

    /* Step 12: notify parent (wake waitpid) */
    {
        tProcess *parent = proc_lock_parent(prp);

        LOGF_T("procmgr_exit: pid=%d parent=%d wap=%p\n",
               pid, parent->pid, (void *)parent->wap);

        if (parent->guardian == prp)
            parent->guardian = NULL;

        /* Do NOT set ZOMBIE before wait_check — on SMP, wait_check
         * sends PROC_CODE_TERM which another CPU processes immediately,
         * before we finish cleanup.  Set ZOMBIE flag AFTER all cleanup
         * is done, and send the pulse ourselves. */
        prp->flags &= ~(QRV_FLG_PROC_TERMING | QRV_FLG_PROC_RING0);

        /* Walk the parent's wait list and wake any matching waiter */
        struct wait_entry **pwap, *wap;
        for (pwap = &parent->wap; (wap = *pwap);) {
            int status = procmgr_wait_check(prp, parent, wap, WEXITED);
            LOGF_T("procmgr_exit: wait_check pid=%d status=%d\n", pid, status);
            if (status > 0) {
                *pwap = wap->next;
                proc_object_free(&wait_souls, wap);
                woke++;
                if (status == WEXITED)
                    break;
            } else {
                pwap = &wap->next;
            }
        }

        LOGF_T("procmgr_exit: pid=%d woke %d waiters\n", pid, woke);

        if (woke == 0 && parent->sys_chp) {
            /*
             * No parent waiter yet — send a pulse to the parent's
             * system thread channel.  The system thread will buffer
             * the exit status in user space; when the parent calls
             * waitpid(), it MsgSends to its own system thread which
             * replies with the buffered info.  No zombie needed.
             *
             * Pack child pid and exit status into the pulse value:
             *   bits 31..16 = exit status (0-255)
             *   bits 15..0  = child pid (low 16 bits)
             *
             * For pids > 65535, the system thread can query procmgr
             * for the full pid.  In practice QRV pids fit in 16 bits.
             */
            int exit_status = prp->siginfo.si_status & 0xFF;
            int pulse_val = (exit_status << 16) | (prp->pid & 0xFFFF);
            __Ring0(kerext_pulse_deliver, &(struct kerext_pulse_args){
                .chp = parent->sys_chp,
                .code = PROC_CODE_CHILD_EXITED,
                .value = pulse_val,
            });
            LOGF_T("procmgr_exit: pid=%d sent exit pulse to parent=%d\n",
                   pid, parent->pid);
        }

        proc_unlock(parent);
    }

    /* Reply to the parent's deferred spawn message if the child died
     * during loading (e.g., executable not found).  loader_exit sends
     * MsgError(rcvid, exit_status) which unblocks the parent's spawnp(). */
    if (prp->lcp) {
        loader_exit(NULL, NULL, prp);
    }

    /* All resources cleaned.  If the parent was already waiting
     * (woke > 0), it has the exit status — destroy immediately.
     * Otherwise, keep a minimal zombie (just tProcess + siginfo)
     * until the parent's waitpid() collects it via procmgr_wait →
     * procmgr_wait_check → PROC_CODE_TERM → procmgr_term. */
    if (woke > 0) {
        ProcessDestroy(pid);
        LOGF_T("procmgr_exit: pid=%d destroyed\n", pid);
    } else {
        prp->flags |= QRV_FLG_PROC_ZOMBIE;
        LOGF_T("procmgr_exit: pid=%d zombie (awaiting parent waitpid)\n", pid);
    }

    return _RESMGR_NOREPLY;
}

/*
 * procmgr_term — PROC_CODE_TERM pulse handler.
 *
 * Called when the parent has collected the zombie's exit status via
 * waitpid().  procmgr_wait_check sends this pulse after WEXITED.
 * Destroys the zombie process and removes it from the process vector.
 */
/*
 * procmgr_term — PROC_CODE_TERM pulse handler.
 *
 * Two entry paths:
 *   1. Zombie reap: parent's waitpid() collected the exit status
 *      (ZOMBIE flag set by procmgr_exit).  Just call ProcessDestroy.
 *   2. Abnormal death: process_threads_destroyed fired because the
 *      last thread died without going through _exit() / procmgr_exit
 *      (e.g. rtld failure → DESTROYALL).  Do resource cleanup here
 *      (channels, timers, FDs, memory) then notify the parent.
 */
int procmgr_term(message_context_t *ctp, int code, unsigned flags, void *handle)
{
    pid_t pid = ctp->msg->pulse.value.sival_int;
    tProcess *prp;
    struct kerext_destroy_args args;
    int woke = 0;

    if (procmgr_scoid != ctp->msg->pulse.scoid)
        return 0;

    if (!(prp = proc_lock_pid(pid)))
        return 0;

    if (prp->flags & QRV_FLG_PROC_ZOMBIE) {
        /* Path 1: already cleaned up by procmgr_exit, just reap */
        proc_unlock(prp);
        ProcessDestroy(pid);
        LOGF_T("procmgr_term: pid=%d reaped\n", pid);
        return 0;
    }

    if (prp->threads.nentries != prp->threads.nfree) {
        /* Threads still alive — not ready for cleanup yet */
        proc_unlock(prp);
        return 0;
    }

    /*
     * Path 2: abnormal death — all threads gone, no procmgr_exit.
     * Do the same resource cleanup steps as procmgr_exit.
     * Skip if procmgr_exit is already handling (TERMING set) or
     * if the process is still being loaded.
     */
    if (prp->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_LOADING)) {
        proc_unlock(prp);
        return 0;
    }

    LOGF_T("procmgr_term: pid=%d abnormal cleanup\n", pid);

    prp->flags |= QRV_FLG_PROC_TERMING | QRV_FLG_PROC_DESTROYALL;
    prp->boundary_addr = VM_KERN_SPACE_BOUNDARY;
    if (!prp->siginfo.si_signo) {
        prp->siginfo.si_signo = SIGCHLD;
        prp->siginfo.si_code = CLD_EXITED;
        prp->siginfo.si_status = 0;
        prp->siginfo.si_pid = pid;
    }
    prp->flags |= QRV_FLG_PROC_WAITINFO;

    /* Cleanup: channels, timers, FDs, connections */
    procmgr_event_destroy(prp);

    unsigned i = -1U;
    tChannel *chp;
    while ((chp = QueryObject(_QUERY_PROCESS, (unsigned)pid,
                              _QUERY_PROCESS_CHANCONS, ++i, &i, 0, 0))) {
        if (chp->type == TYPE_CHANNEL) {
            args.prp = prp;
            args.id = (int)i;
            __Ring0(kerext_channel_destroy, &args);
        }
    }

    i = -1U;
    while (QueryObject(_QUERY_PROCESS, (unsigned)pid,
                       _QUERY_PROCESS_TIMERS, ++i, &i, 0, 0)) {
        args.prp = prp;
        args.id = (int)i;
        __Ring0(kerext_timer_destroy, &args);
    }

    i = -1U;
    while (QueryObject(_QUERY_PROCESS, (unsigned)pid,
                       _QUERY_PROCESS_FDCONS, ++i, &i, 0, 0)) {
        args.prp = prp;
        args.id = (int)i;
        __Ring0(kerext_connect_detach, &args);
    }
    i = -1U;
    while ((chp = QueryObject(_QUERY_PROCESS, (unsigned)pid,
                              _QUERY_PROCESS_CHANCONS, ++i, &i, 0, 0))) {
        if (chp->type == TYPE_CONNECTION) {
            args.prp = prp;
            args.id = (int)(QRV_SIDE_CHANNEL | i);
            __Ring0(kerext_connect_detach, &args);
        }
    }

    sysmgr_conf_destroy(prp);
    rsrcdbmgr_destroy_process(prp);

    /* Unmap memory */
    proc_unlock(prp);
    (void) proc_lock_pid(pid);
    if (prp->memory) {
        if (!(prp->flags & QRV_FLG_PROC_VFORKED)) {
            prp->pls = NULL;
            if (proc_wlock_adp(prp) != -1) {
                proc_lock_owner_mark(prp);
                memmgr.munmap(prp, 0, ~(size_t)0, 0);
                proc_unlock_adp(prp);
            }
        }
        proc_wlock_adp(sysmgr_prp);
        while (ProcessShutdown(prp, 0) == -1 && errno == EAGAIN)
            ;
        proc_unlock_adp(sysmgr_prp);
    }
    proc_unlock(prp);

    while (ProcessShutdown(prp, 0) == -1 && errno == EAGAIN)
        ;

    /* Detach pathmgr nodes */
    if (prp->root) {
        pathmgr_node_detach(prp->root);
        prp->root = NULL;
    }
    if (prp->cwd) {
        pathmgr_node_detach(prp->cwd);
        prp->cwd = NULL;
    }
    if (prp->debug_name) {
        free(prp->debug_name);
        prp->debug_name = NULL;
    }

    /* Notify parent */
    {
        tProcess *parent = proc_lock_parent(prp);

        if (parent->guardian == prp)
            parent->guardian = NULL;

        prp->flags &= ~(QRV_FLG_PROC_TERMING | QRV_FLG_PROC_RING0);

        struct wait_entry **pwap, *wap;
        for (pwap = &parent->wap; (wap = *pwap);) {
            int status = procmgr_wait_check(prp, parent, wap, WEXITED);
            if (status > 0) {
                *pwap = wap->next;
                proc_object_free(&wait_souls, wap);
                woke++;
                if (status == WEXITED)
                    break;
            } else {
                pwap = &wap->next;
            }
        }

        if (woke == 0 && parent->sys_chp) {
            int exit_status = prp->siginfo.si_status & 0xFF;
            int pulse_val = (exit_status << 16) | (prp->pid & 0xFFFF);
            __Ring0(kerext_pulse_deliver, &(struct kerext_pulse_args){
                .chp = parent->sys_chp,
                .code = PROC_CODE_CHILD_EXITED,
                .value = pulse_val,
            });
        }

        proc_unlock(parent);
    }

    if (prp->lcp) {
        loader_exit(NULL, NULL, prp);
        prp->lcp = NULL;
    }

    if (woke > 0) {
        ProcessDestroy(pid);
    } else {
        prp->flags |= QRV_FLG_PROC_ZOMBIE;
    }

    LOGF_T("procmgr_term: pid=%d cleanup done\n", pid);
    return 0;
}
