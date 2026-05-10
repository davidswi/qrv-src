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
#include <sys/mman.h>
#include <sys/storage.h>

struct proc_mux_lock {
    struct proc_mux_lock *next;
    unsigned requestors;
    kmutex_t mux;
};

static struct proc_mux_lock *mux_free_list;
static kmutex_t mux_mutex = KMUTEX_INITIALIZER;
struct proc_mux_lock fallback_lock = { NULL, ~0U, KMUTEX_RMUTEX_INIT };

static int rdecl acquire_lock(struct proc_mux_lock **lpp)
{
    struct proc_mux_lock *lp;
    int rc;

    lp = *lpp;
    if (lp == NULL) {
        lp = mux_free_list;
        if (lp != NULL) {
            mux_free_list = lp->next;
        } else {
            if (fallback_lock.requestors == ~0U) {
                pthread_mutexattr_t attr;
                int err;
                (void) pthread_mutexattr_init(&attr);
                (void) pthread_mutexattr_setrecursive(&attr, PTHREAD_RECURSIVE_ENABLE);
                err = mutex_init(&fallback_lock.mux, &attr);
                CRASHCHECK(err != EOK);
                (void) pthread_mutexattr_destroy(&attr);
                fallback_lock.requestors = 0;
            }
            lp = _smalloc(sizeof(*lp));
            if (lp == NULL) {
                /* devolve to a single lock if we can't allocate a new lock structure */
                lp = &fallback_lock;
                goto fallback;
            }
            lp->requestors = 0;
            /*
             * Match fallback_lock's recursive semantics: taskman has
             * reentrant paths that take the same prp's mux twice on
             * one thread (e.g. QueryObject → handler → proc_lock_pid
             * of the same pid).  Without PTHREAD_RECURSIVE_ENABLE the
             * mutex is non-recursive + error-check, and the second
             * lock returns EDEADLK and crash()es below.  Hit on U740
             * 2026-04-25 starting pci-server.
             */
            {
                pthread_mutexattr_t attr;
                (void) pthread_mutexattr_init(&attr);
                (void) pthread_mutexattr_setrecursive(&attr,
                                                      PTHREAD_RECURSIVE_ENABLE);
                (void) mutex_init(&lp->mux, &attr);
                (void) pthread_mutexattr_destroy(&attr);
            }
        }
    }
  fallback:
    *lpp = lp;
    lp->requestors++;
    _kmutex_unlock(&mux_mutex);
#ifdef NDEBUG
    _kmutex_lock(&lp->mux);
#else
    /*
     * One-line diagnostic kept around in the non-NDEBUG build: on
     * any mutex_lock error we log lp / &mux / owner / count / rc so
     * that if the recursive-mutex fix above isn't the full story, we
     * see exactly what went wrong instead of a blind crash().  Once
     * we've gone two kernel revs without this firing, remove.
     */
    rc = mutex_lock(&lp->mux);
    if (rc != EOK) {
        kprintf("proc_mux_lock: mutex_lock(lp=%p mux=%p owner=%#lx "
                "count=%ld) rc=%d\n",
                (void *)lp, (void *)&lp->mux,
                (unsigned long)lp->mux.owner,
                (long)lp->mux.count, rc);
        crash();
    }
#endif
    return EOK;
}

static void rdecl release_lock(struct proc_mux_lock **lpp)
{
    struct proc_mux_lock *lp = *lpp;

#ifdef NDEBUG
    _kmutex_unlock(&lp->mux);
#else
    if (lp == NULL)
        crash();
    if (mutex_unlock(&lp->mux) != EOK) {
        crash();
    }
#endif
    _kmutex_lock(&mux_mutex);
    lp->requestors--;
    if (lp->requestors == 0 && lp != &fallback_lock) {
        *lpp = NULL;
        lp->next = mux_free_list;
        mux_free_list = lp;
    }
    _kmutex_unlock(&mux_mutex);
}


tProcess *proc_lookup_pid(pid_t pid)
{
    tProcess *prp;

    prp = QueryObject(_QUERY_PROCESS, (unsigned)pid, _QUERY_PROCESS_VECTOR, 0, 0, 0, 0);
    if (prp != NULL) {
        // We can say the query is done early because the code calling
        // this function knows that the returned process is in a state
        // where it can't terminate on us.
        QueryObjectDone(prp);
    }
    return prp;
}

tProcess *proc_lock_pid(pid_t pid)
{
    tProcess *prp;
    int r;

    while (1) {
        _kmutex_lock(&mux_mutex);
        prp = QueryObject(_QUERY_PROCESS, (unsigned)pid, _QUERY_PROCESS_VECTOR, 0, 0, 0, 0);
        if (prp == NULL) {
            _kmutex_unlock(&mux_mutex);
            return NULL;
        }
        r = acquire_lock(&prp->lock);

        // Can say the query is done here because we've acquired the
        // process lock and that will keep the terminator thread from
        // releasing the tProcess structure (or acquire_lock failed and we
        // don't need the prp).
        QueryObjectDone(prp);

        if (r != EOK) {
#ifndef NDEBUG
            crash();
            /* NOTREACHED */
#endif
            return NULL;
        }

        /*
           We have to check to see if the entry matches what we asked for before we
           actually locked the pid. There are two cases here that concern us.  The
           first is that the prp/pid value switched while we weren't looking or that
           the pid is terminating, both caused by exec/ProcessSwap().  As a result we
           loop until we get a NULL reply from the QueryObject() which is the definitive
           answer that a pid is gone.  We get into this condition running wh1_exec where
           a large number of execs and context switches occur.
         */
        if (prp->pid == pid) {
            break;
        }
        release_lock(&prp->lock);
    }
    return prp;
}

void proc_unlock(tProcess * prp)
{
    release_lock(&prp->lock);
}

tProcess *proc_lock_parent(tProcess * prp)
{
    tProcess *parent;
    uint64_t sleepl;
    unsigned count;

    // Parent could be in a death transition
    count = 0;
    for (;;) {
        parent = proc_lock_pid(prp->parent->pid);
        if (parent != NULL)
            break;
        if (count > 100) {
            // Sleep for one tick to give the transition more time to complete
            sleepl = 1;
            TimerTimeout(CLOCK_MONOTONIC, QRV_TIMEOUT_NANOSLEEP, NULL, &sleepl, NULL);
        } else if (count > 50) {
            // Give other guys a chance to run
            (void) SchedYield();
        }
        ++count;
        CRASHCHECK(count == 0);
    }
    return parent;
}

int rdecl proc_mux_lock(struct proc_mux_lock **mp)
{
    _kmutex_lock(&mux_mutex);
    return acquire_lock(mp);
}

int rdecl proc_mux_unlock(struct proc_mux_lock **mp)
{
    release_lock(mp);
    return 0;
}

int rdecl proc_mux_haslock(struct proc_mux_lock **mp, int owner)
{
    int hasit;

    hasit = 0;
    _kmutex_lock(&mux_mutex);
    if (*mp != NULL) {
        if (owner == 0)
            owner = (int)__tls()->__owner;
        if (((*mp)->mux.owner & ~QRV_SYNC_WAITING) == (unsigned long)owner) {
            hasit = 1;
        }
    }
    _kmutex_unlock(&mux_mutex);
    return hasit;
}


kmutex_t object_allocator_mutex = KMUTEX_INITIALIZER;

void *proc_object_alloc(tSoul * soulp)
{
    void *ptr;

    if (KerextAmInKernel()) {
        return object_alloc(0, soulp);
    }

    mutex_lock(&object_allocator_mutex);
    ptr = object_alloc(0, soulp);
    mutex_unlock(&object_allocator_mutex);

    return ptr;
}


void proc_object_free(tSoul * soulp, void *ptr)
{
    if (KerextAmInKernel()) {
        object_free(0, soulp, ptr);
        return;
    }

    mutex_lock(&object_allocator_mutex);
    object_free(0, soulp, ptr);
    mutex_unlock(&object_allocator_mutex);
}

int proc_error(int ret, tProcess * prp)
{
    if (prp != NULL)
        proc_unlock(prp);

    return ret;
}

int proc_isaccess(tProcess * prp, struct _msg_info *rcvinfo)
{
    struct _client_info info;

    return ConnectClientInfo(rcvinfo->scoid, &info, 0) == -1 ? 0 :
        (info.cred.euid == 0 || (prp && prp->cred->info.euid == info.cred.euid));
}

int proc_status(resmgr_context_t * ctp, int status)
{
#ifdef CONFIG_TRACE_TASKMAN_MSGS
    if (status == (int)_RESMGR_NOREPLY) {
        kprintf("TM<  rcvid=%-6d NOREPLY\n", ctp->rcvid);
    } else if (status > 0) {
        kprintf("TM<  rcvid=%-6d errno=%d\n", ctp->rcvid, status);
    } else {
        kprintf("TM<  rcvid=%-6d status=%d nparts=%d\n",
                ctp->rcvid, ctp->status, -status);
    }
#endif

    if (status == (int) _RESMGR_NOREPLY) {
        // nothing to do
    } else if (status > 0) {
        MsgError(ctp->rcvid, status);
    } else {
        MsgReplyv(ctp->rcvid, ctp->status, ctp->iov + 0, -status);
    }

    return 0;
}


