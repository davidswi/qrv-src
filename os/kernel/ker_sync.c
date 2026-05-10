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

int kdecl ker_sync_create(tThread * act, struct kerargs_sync_create *kap)
{
    struct _sync_attr *attr;
    sync_t *sync;
    unsigned type;
    long count;
    tSync *syp;
    struct syncevent_entry *syncep = NULL;

    type = kap->type;
    sync = kap->sync;
    attr = kap->attr;

    WR_VERIFY_PTR(act, sync, sizeof(*sync));
    WR_PROBE_INT(act, sync, sizeof(*sync) / sizeof(int));

    if (attr) {
        RD_VERIFY_PTR(act, attr, sizeof(*attr));
    }

    switch (type) {
    case QRV_SYNC_MUTEX_FREE:
        count = QRV_SYNC_NONRECURSIVE;
        if (attr != NULL) {
            if ((attr->flags & PTHREAD_RECURSIVE_MASK) != PTHREAD_RECURSIVE_DISABLE) {
                count &= ~QRV_SYNC_NONRECURSIVE;
            }
            if (attr->flags & PTHREAD_ERRORCHECK_DISABLE) {
                count |= QRV_SYNC_NOERRORCHECK;
            }
        }
        if (attr) {
            switch (attr->protocol) {
            case PTHREAD_PRIO_INHERIT:
                break;

            case PTHREAD_PRIO_PROTECT:
                {
                    int pri = attr->prioceiling;

                    if ((pri < 1) || (pri >= NUM_PRI)
                        || (act->process->cred->info.euid != 0 && pri >= kopt.priv_prio)) {
                        return EINVAL;
                    }
                    lock_kernel();
                    if ((syncep = object_alloc(NULL, &thread_souls)) == NULL) {
                        return EAGAIN;
                    }
                    syncep->type = TYPE_SYNCEVENT;
                    syncep->subtype = SYNCEVENT_SUBTYPE_PRIORITYCEILING;
                    syncep->priority = (uint8_t)pri;
                    ((tThread *) syncep)->args.mu.owner = 0;
                    ((tThread *) syncep)->args.mu.next = 0;
                    ((tThread *) syncep)->args.mu.prev = 0;
                    count |= QRV_SYNC_PRIOCEILING;
                    break;
                }

            case PTHREAD_PRIO_NONE:
                count |= QRV_SYNC_PRIONONE;
                break;

            default:
                return EINVAL;
            }
        }
        // attr->flags & PTHREAD_PROCESSSHARED_MASK
        break;

    case QRV_SYNC_COND:
        count = CLOCK_REALTIME;
        if (attr) {
            count = attr->clockid;
        }
        switch (count) {
        case CLOCK_MONOTONIC:
        case CLOCK_REALTIME:
        case CLOCK_SOFTTIME:
            break;
        default:
            return EINVAL;
        }

        // attr->flags & PTHREAD_PROCESSSHARED_MASK
        // attr->clockid
        break;

    case QRV_SYNC_SEM:
        if (attr) {
            if ((unsigned) attr->protocol > SEM_VALUE_MAX) {
                return EINVAL;
            }
            count = (unsigned) attr->protocol;
        } else {
            count = 0;
        }
        // attr->flags & PTHREAD_PROCESSSHARED_MASK
        break;

    default:
        return EINVAL;
    }

    lock_kernel();

    if ((syp =
         sync_create(act->process, sync, attr ? attr->flags : 0U)) == NULL) {
        if (syncep) {
            object_free(NULL, &syncevent_souls, syncep);
        }
        return ENOERROR;        //status already set by sync_create()
    }

    if (syncep) {
        pril_add(&syp->waiting, syncep);
    }

    // We don't know what kind of sync it is, so initialize it
    // to a free mutex. The lib will change it to what it should be.
    sync->count = count;
    sync->owner = type;


    return EOK;
}


int kdecl ker_sync_destroy(tThread * act, struct kerargs_sync_destroy *kap)
{

    sync_t *sync = kap->sync;

    WR_VERIFY_PTR(act, sync, sizeof(*sync));

#if CONFIG_PROCESSORS_MAX > 1
    // Reference sync so it will fault if not-present or invalid.
    // We do this with atomic_set rather than the usual
    // "WR_PROBE_INT(act, &sync->owner, 1)" because another CPU in an
    // SMP system might be playing around with the memory at the same time
    // and the WR_PROBE_INT accessing is *not* SMP safe. Don't do this to
    // us again!
    atomic_set_64(&sync->owner, 0);
#else
    WR_PROBE_INT(act, &sync->owner, 1);
#endif
    // Check for a statically created mutex.
    if (sync->owner == QRV_SYNC_INITIALIZER) {
        // The lock is needed so if we are not ripped out
        // the kernel after setting it to QRV_SYNC_DESTROYED (-2).
        lock_kernel();
        sync->owner = QRV_SYNC_DESTROYED;
        return EOK;
    }

    return sync_destroy(act->process, sync);
}

void sync_mutex_lock(tThread * act, sync_t * sync, int flags)
{
    tThread *thp;
    tThread *first;
    tProcess *prp;
    tSync *syp;
    int id;
    unsigned long owner;
    unsigned long *owp;
    unsigned ceiling;
    long count;
    struct syncevent_entry *syncep;

    // Verify the sync exists.
    if ((syp = sync_lookup(sync, QRV_SYNC_MUTEX_FREE)) == NULL) {
        return;
    }
    // This is needed in an SMP machine to make a thread which is
    // running on another machine and about to release the mutex
    // (while we are in this code) go into the kernel.
    owp = &sync->owner;
    ceiling = 0;
    syncep = 0;
    if ((sync->count & QRV_SYNC_PRIOCEILING) && !(flags & _MUTEXLOCK_FLAGS_NOCEILING)) {
        for (syncep = pril_first(&syp->waiting); syncep; syncep = pril_next(syncep)) {
            if (TYPE_MASK(syncep->type) == TYPE_SYNCEVENT
                && syncep->subtype == SYNCEVENT_SUBTYPE_PRIORITYCEILING) {
                ceiling = syncep->priority;
                break;
            }
        }
        if (ceiling < act->priority) {
            lock_kernel();
            kererr(act, EINVAL);
            return;
        }
    }

  retry:
    if (*owp == QRV_SYNC_DESTROYED) {
        kererr(act, EINVAL);
        return;
    }
    atomic_set_64(owp, QRV_SYNC_WAITING);
    // Make sure we reference the count field before we lock the kernel - it
    // could be on a different page from the owner. We're only interested
    // the QRV_SYNC_PRIONONE bit, so it doesn't matter if another CPU
    // twiddles count in the meantime - the QRV_SYNC_PRIONONE bit value
    // will be maintained.
    count = sync->count;
    lock_kernel();

    // Try and acquire the mutex. There are three return values.
    // QRV_SYNC_WAITING   - we got the mutex and it is ours.
    // 0                   - we did not get it but should have
    // xxx                 - another thread has it
    owner = *owp;

    // Check if there are any waiting threads
    thp = pril_first(&syp->waiting);
    while (thp && TYPE_MASK(thp->type) != TYPE_THREAD) {
        thp = pril_next(thp);
    }
    if (thp == NULL || thp->priority < act->priority || (act->flags & QRV_FLG_THR_ACQUIRE_MUTEX)) {
        if ((owner = _mux_smp_cmpxchg_ul(owp, 0, QRV_SYNC_WAITING)) == QRV_SYNC_WAITING) {
            act->timeout_flags = 0;
            *owp = SYNC_OWNER(act);
            if (ceiling) {
                // Mutex hold list is linked through the prioceiling syncevent
                thp = (tThread *) syncep;
            }
            if (thp) {
                if (thp->args.mu.owner) {
                    mutex_holdlist_rem(syp);
                }
                thp->args.mu.owner = *owp;
                *owp |= QRV_SYNC_WAITING;
                mutex_holdlist_add(act, syp);
            }
            if (ceiling) {
                adjust_priority(act, ceiling, act->dpp, 1);
            }
            SETKSTATUS(act, EOK);
            return;
        }

    } else if (owner == QRV_SYNC_MUTEX_FREE) {
        //Another CPU unlocked the thing on us
        goto retry;
    } else if (owner == QRV_SYNC_WAITING) {
        thp = pril_first(&syp->waiting);
        if (thp != NULL) {
            unsigned type;

            type = TYPE_MASK(thp->type);
            if (type == TYPE_THREAD
                || (type == TYPE_SYNCEVENT
                    && ((struct syncevent_entry *) thp)->subtype ==
                    SYNCEVENT_SUBTYPE_PRIORITYCEILING)) {
                if (thp->args.mu.owner) {
                    mutex_holdlist_rem(syp);
                    thp->args.mu.owner = 0;
                }
                sync_wakeup(syp, 0);
                thp = pril_first(&syp->waiting);
                if (thp != NULL) {
                    type = TYPE_MASK(thp->type);
                    if (type == TYPE_THREAD
                        || (type == TYPE_SYNCEVENT
                            && ((struct syncevent_entry *) thp)->subtype ==
                            SYNCEVENT_SUBTYPE_PRIORITYCEILING)) {
                        thp->args.mu.owner = 0;
                    }
                }
            }
        }
    }

    if (IMTO(act, STATE_MUTEX)) {
        kererr(act, ETIMEDOUT);
        return;
    }

    // Block waiting for the mutex to be unlocked.
    act->args.mu.mutex = sync;
    act->args.mu.saved_timeout_flags = 0;
    // Call unready() instead of block() the thread may not me active.
    unready(act, STATE_MUTEX);
    act->blocked_on = (void *) syp;
    act->args.mu.owner = 0;
    thp = pril_first(&syp->waiting);
    if ((thp != NULL) && TYPE_MASK(thp->type) == TYPE_THREAD && act->priority > thp->priority) {
        if (thp->args.mu.owner) {
            mutex_holdlist_rem(syp);
            thp->args.mu.owner = 0;
        }
    }
    pril_add(&syp->waiting, act);

    // Check for priority inversion and avoid via priortity inheritence.
    if (count & QRV_SYNC_PRIONONE) {
        act->args.mu.owner = 0;
    } else if (pril_first(&syp->waiting) == act) {
        // Try and determine who is using it.
        thp = NULL;
        id = SYNC_PINDEX(owner);
        if (id && id < process_vector.nentries && VECP(prp, &process_vector, id)) {
            thp = vector_lookup(&prp->threads, SYNC_TID(owner));
            if (thp != NULL) {
                mutex_holdlist_add(thp, syp);
                act->args.mu.owner = owner;
            }
        }
        for (;;) {
            tChannel *chp;
            int i;

            if (thp == NULL)
                goto done;
            if (act->priority <= thp->priority)
                goto done;

            adjust_priority(thp, act->priority, thp->dpp, 1);
            /* recursive checking */
            switch (thp->state) {
            case STATE_SEND:
                /* not recursively raise priority in send block case */
                chp = thp->blocked_on;
                if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) == 0) {
                    for (i = 0; i < chp->process->threads.nentries; ++i) {
                        if (VECP(thp, &chp->process->threads, i) && thp->priority < act->priority
                            && thp->last_chid == chp->chid) {
                            adjust_priority(thp, act->priority, thp->dpp, 1);
                        }
                    }
                }
                goto done;

            case STATE_REPLY:
                /* recursively raise the priority of the server thread */
                chp = thp->blocked_on;
                if ((chp->flags & QRV_FLG_CHF_FIXED_PRIORITY) != 0) {
                    goto done;
                }
                thp = thp->args.ms.server;
                break;

            case STATE_MUTEX:
                syp = thp->blocked_on;
                first = pril_first(&syp->waiting);
                owner = first->args.mu.owner;
                thp = NULL;
                id = SYNC_PINDEX(owner);
                if (id && id < process_vector.nentries && VECP(prp, &process_vector, id)) {
                    thp = vector_lookup(&prp->threads, SYNC_TID(owner));
                }
                break;

            default:
                goto done;
            }
        }
      done:;
    }

    SETKSTATUS(act, EOK);
}

int kdecl ker_sync_mutex_lock(tThread * act, struct kerargs_sync_mutex_lock *kap)
{
    sync_t *sync = kap->sync;


    sync_mutex_lock(act, sync, 0);
    act->args.mu.incr = 0;      // C library takes care of manipulating the count
    return ENOERROR;
}

int kdecl ker_sync_mutex_revive(tThread * act, struct kerargs_sync_mutex_revive *kap)
{
    sync_t *sync = kap->sync;

    WR_VERIFY_PTR(act, sync, sizeof(sync_t));
    if (sync->owner == QRV_SYNC_DEAD) {
        WR_PROBE_INT(act, sync, sizeof(sync_t) / sizeof(int));
        lock_kernel();
        sync->owner = QRV_SYNC_WAITING;
        sync->count = (sync->count & ~QRV_SYNC_COUNTMASK) | 1;
        act->flags |= QRV_FLG_THR_ACQUIRE_MUTEX;
        sync_mutex_lock(act, sync, 0);
        act->flags &= ~QRV_FLG_THR_ACQUIRE_MUTEX;
    } else {
        kererr(act, EINVAL);
    }
    return ENOERROR;
}


//
// This call is really more of a mutex check waiting call than an unlock call.
// It will of course also unlock a mutex, however, since the unlock is
// typically done via a cmpxchg in the user code the mutex is typically
// unlocked when you enter. In which case we do the main job of seeing
// who to wakeup. Those woken up will try and reacquire the mutex.
//
void sync_mutex_unlock(tThread * act, sync_t * sync, unsigned incr)
{
    tSync *syp;
    tThread *thp;
    unsigned long *owp = &sync->owner;

    // Verify the sync exists.
    if ((syp = sync_lookup(sync, QRV_SYNC_MUTEX_FREE)) == NULL) {
        /*
         * Mutex not in sync hash — this happens for kernel mutexes
         * (kmutex_t) that use the inline fast-path and never register.
         * If we own it, just clear the owner directly.
         * Clear any kererr set by sync_lookup.
         */
        if ((*owp & ~QRV_SYNC_WAITING) == SYNC_OWNER(act)) {
            lock_kernel();
            sync->count -= incr;
            *owp = 0;
            SETKSTATUS(act, 0);
            act->flags &= ~QRV_FLG_THR_KERERR_SET;
        }
        return;
    }

    // If I own it, then release it.
    if ((*owp & ~QRV_SYNC_WAITING) == SYNC_OWNER(act)) {
        WR_PROBE_INT(act, sync, sizeof(*sync) / sizeof(int));
        lock_kernel();
        sync->count -= incr;
        thp = pril_first(&syp->waiting);
        if ((thp != NULL) &&
            (TYPE_MASK(thp->type) == TYPE_THREAD
             || ((thp = pril_next(thp)) && (TYPE_MASK(thp->type) == TYPE_THREAD)))) {
            *owp = QRV_SYNC_WAITING;
        } else {
            *owp = 0;
        }
    }

    lock_kernel();

    // Get the first waiting thread, make it ready and set a flag to force it
    // to re-acquire the mutex.
    thp = pril_first(&syp->waiting);
    if (thp != NULL) {
        unsigned type;

        type = TYPE_MASK(thp->type);

        if (type == TYPE_THREAD
            || (type == TYPE_SYNCEVENT
                && ((struct syncevent_entry *) thp)->subtype ==
                SYNCEVENT_SUBTYPE_PRIORITYCEILING)) {
            if (thp->args.mu.owner) {
                mutex_holdlist_rem(syp);
            }
            sync_wakeup(syp, 0);
            // Set waiting flag if anyone else is waiting.
            thp = pril_first(&syp->waiting);
            if (thp != NULL) {
                tThread *next;

                type = TYPE_MASK(thp->type);
                if (type == TYPE_THREAD
                    || ((next = pril_next(thp)) && TYPE_MASK(next->type) == TYPE_THREAD)) {
                    atomic_set_64(owp, QRV_SYNC_WAITING);
                    thp->args.mu.owner = 0;
                } else if (type == TYPE_SYNCEVENT
                           && ((struct syncevent_entry *) thp)->subtype ==
                           SYNCEVENT_SUBTYPE_PRIORITYCEILING) {
                    thp->args.mu.owner = 0;
                }
            }
        }
    }

    // Check for inheritence and adjust priority back
    if (act->priority > act->real_priority) {
        unsigned priority;
        tThread *thp2;

        priority = act->real_priority;
        syp = act->mutex_holdlist;
        if (syp != NULL) {
            thp2 = pril_first(&syp->waiting);
            if (thp2 != NULL) {
                if (priority < thp2->priority) {
                    priority = thp2->priority;
                }
            }
        }
        if (act->priority > priority) {
            adjust_priority(act, priority, act->dpp, 1);
        }
    }

    // Allow other thread at same priority equal access to mutex.
//**** removed because ker_sync_condvar_wait calls this
//  if(act == actives[get_cpunum()])
//      yield();

    SETKSTATUS(act, EOK);
}

int kdecl ker_sync_mutex_unlock(tThread * act, struct kerargs_sync_mutex_unlock *kap)
{
    sync_t *sync = kap->sync;
    sync_mutex_unlock(act, sync, 0);
    return ENOERROR;
}

int mutex_set_prioceiling(tSync * syp, unsigned ceiling, unsigned *ceiling_old)
{
    struct syncevent_entry *syncep;

    for (syncep = pril_first(&syp->waiting); syncep; syncep = pril_next(syncep)) {
        if (TYPE_MASK(syncep->type) == TYPE_SYNCEVENT
            && syncep->subtype == SYNCEVENT_SUBTYPE_PRIORITYCEILING) {
            *ceiling_old = syncep->priority;
            syncep->priority = (uint8_t)ceiling;
            return ENOERROR;
        }
    }
    return EINVAL;
}

int kdecl ker_sync_ctl(tThread * act, struct kerargs_sync_ctl *kap)
{
    tSync *syp;
    tProcess *prp = act->process;
    struct syncevent_entry *syncep;
    struct sigevent *event;

    // Verify the sync exists.
    if ((syp = sync_lookup(kap->sync, QRV_SYNC_MUTEX_FREE)) == NULL) {
        return ENOERROR;
    }

    switch (kap->cmd) {
    case QRV_SCTL_SETPRIOCEILING:
        {
            int ceiling;
            unsigned ceiling_old = 0;
            int ret;

            RD_VERIFY_PTR(act, kap->data, sizeof(int *));
            ceiling = *(int *) kap->data;
            if ((ceiling < 1) || (ceiling >= NUM_PRI)
                || (prp->cred->info.euid != 0 && (unsigned)ceiling >= kopt.priv_prio)) {
                return EINVAL;
            }
            if (!(kap->sync->count & QRV_SYNC_PRIOCEILING)) {
                return EINVAL;
            }

            /* check if the calling thread has locked the mutex */
            if ((kap->sync->owner & ~QRV_SYNC_WAITING) == SYNC_OWNER(act)) {
                /* change the ceiling and return */
                lock_kernel();
                ret = mutex_set_prioceiling(syp, (unsigned)ceiling, &ceiling_old);
                SETKSTATUS(act, ceiling_old);
                return ret;
            }

            /* try to lock the mutex */
            sync_mutex_lock(act, kap->sync, _MUTEXLOCK_FLAGS_NOCEILING);

            /* kernel is locked at this point by sync_mutex_lock */
            /* check if the mutex is locked successfully */
            if ((kap->sync->owner & ~QRV_SYNC_WAITING) == SYNC_OWNER(act)) {
                /* change the ceiling, unlock the mutex, and return */
                ret = mutex_set_prioceiling(syp, (unsigned)ceiling, &ceiling_old);
                sync_mutex_unlock(act, kap->sync, 0);
                SETKSTATUS(act, ceiling_old);
                return ret;
            }

            /* set the specret flag, let the thread change the ceiling when specret */
            act->flags |= QRV_FLG_THR_MUTEX_CEILING;
            act->args.mu.ceiling = (uint8_t)ceiling;

            return ENOERROR;
        }

    case QRV_SCTL_GETPRIOCEILING:
        WR_VERIFY_PTR(act, kap->data, sizeof(int *));
        WR_PROBE_OPT(act, kap->data, sizeof(int *));
        if (!(kap->sync->count & QRV_SYNC_PRIOCEILING)) {
            return EINVAL;
        }
        for (syncep = pril_first(&syp->waiting); syncep; syncep = pril_next(syncep)) {
            if (TYPE_MASK(syncep->type) == TYPE_SYNCEVENT
                && syncep->subtype == SYNCEVENT_SUBTYPE_PRIORITYCEILING) {
                *(int *) kap->data = syncep->priority;
                return EOK;
            }
        }
        return EINVAL;

    case QRV_SCTL_SETEVENT:
        {
            int dead = (kap->sync->owner == QRV_SYNC_DEAD);

            event = (struct sigevent *) kap->data;
            if (event != NULL) {
                RD_VERIFY_PTR(act, event, sizeof(struct sigevent));
                RD_PROBE_INT(act, event, sizeof(struct sigevent) / sizeof(int));
            }

            // search the queue for an exsisting event
            for (syncep = pril_first(&syp->waiting); syncep; syncep = pril_next(syncep)) {
                if (syncep->un.ev.process == prp && TYPE_MASK(syncep->type) == TYPE_SYNCEVENT
                    && syncep->subtype == SYNCEVENT_SUBTYPE_EVENT)
                    /*PR46285  allow any thread in same process to change/delete the sigevent */  {
                    if (event == NULL || SIGEV_GET_TYPE(event) == SIGEV_NONE) {
                        lock_kernel();
                        // release
                        pril_rem(&syp->waiting, syncep);
                        object_free(prp, &syncevent_souls, syncep);
                    } else {
                        struct sigevent tmp;

                        // replace
                        memcpy(&tmp, event, sizeof(struct sigevent));   //to prevent a patial copy when error
                        lock_kernel();
                        memcpy(&syncep->un.ev.event, &tmp, sizeof(struct sigevent));
                        if (dead) {
                            sigevent_exe(&syncep->un.ev.event, act, 1);
                        }
                    }
                    return EOK;
                    }
            }

            if (event == NULL || SIGEV_GET_TYPE(event) == SIGEV_NONE) {
                return EOK;
            }

            lock_kernel();
            if ((syncep = object_alloc(prp, &syncevent_souls)) == NULL) {
                return EAGAIN;
            }

            syncep->type = TYPE_SYNCEVENT;
            syncep->subtype = SYNCEVENT_SUBTYPE_EVENT;
            syncep->un.ev.process = prp;
            syncep->un.ev.tid = act->tid;
            memcpy(&syncep->un.ev.event, event, sizeof(struct sigevent));
            pril_add(&syp->waiting, syncep);

            if (dead) {
                sigevent_exe(&syncep->un.ev.event, act, 1);
            }

            return EOK;
        }

    default:
        return ENOSYS;
    }
}


int kdecl ker_sync_condvar_wait(tThread * act, struct kerargs_sync_condvar_wait *kap)
{
    tSync *syp;
    sync_t *sync;
    unsigned incr;

    // Verify the sync exists.
    if ((syp = sync_lookup(sync = kap->sync, QRV_SYNC_COND)) == NULL) {
        return ENOERROR;
    }

    // For compatibility with older libraries.
    if (sync->owner == 0) {
        sync->owner = QRV_SYNC_COND;
    }

    // Verify it is a condvar.
    if (sync->owner != QRV_SYNC_COND) {
        return EINVAL;
    }

    // Make sure I own the attached mutex!
    if ((kap->mutex->owner & ~QRV_SYNC_WAITING) != SYNC_OWNER(act)) {
        return EPERM;
    }

    if (PENDCAN(TLS_FLAGS_SAFE(act))) {
        lock_kernel();
        SETKIP_FUNC(act, act->process->canstub);
        return ENOERROR;
    }

    if ((kap->mutex->count & QRV_SYNC_COUNTMASK) > 0) {
        // The kernel is responsible for manipulating the mutex count field
        // while handling a condvar wait.
        incr = 1;
    } else {
        // If the count is zero, silly user used the inline _mutex_lock()
        // to acquire the mutex and we don't want to fiddle the count
        // when the condvar wakes up.
        incr = 0;
    }

    // Release the attached mutex. sync_mutex_unlock will call lock_kernel();
    sync_mutex_unlock(act, kap->mutex, incr);
    if (act->flags & QRV_FLG_THR_KERERR_SET) {
        // If the sync_mutex_unlock signalled an error on the thread,
        // we need to abort the rest of the operation.
        return ENOERROR;
    }

    act->flags |= QRV_FLG_THR_ACQUIRE_MUTEX;
    act->args.mu.mutex = kap->mutex;
    act->args.mu.saved_timeout_flags = 0;
    act->args.mu.owner = 0;
    act->args.mu.incr = incr;

    //
    // POSIX says that we should release and re-acquire the mutex in the
    // timeout case.
    //
    if (IMTO(act, STATE_CONDVAR)) {
        if (act == get_active_thread(get_cpunum())) {
            yield();
        }
        return ETIMEDOUT;
    }

    // Block waiting for the condvar to be signaled.
    // Call unready() instead of block() the thread may not me active.
    unready(act, STATE_CONDVAR);

    act->blocked_on = (void *) syp;
    pril_add(&syp->waiting, act);
    return EOK;
}


int kdecl ker_sync_condvar_signal(tThread * act, struct kerargs_sync_condvar_signal *kap)
{
    tSync *syp;
    sync_t *sync;
    int all = (volatile int) kap->all;

    // Verify the sync exists.
    if ((syp = sync_lookup(sync = kap->sync, QRV_SYNC_COND)) == NULL) {
        return ENOERROR;
    }

    // For compatibility with older libraries
    if (sync->owner == 0) {
        sync->owner = QRV_SYNC_COND;
    }

    // Verify it is a condvar.
    if (sync->owner != QRV_SYNC_COND) {
        return EINVAL;
    }

    lock_kernel();

    // Get the waiting thread/threads and and make it/them ready.
    sync_wakeup(syp, all);

    return EOK;
}


int kdecl ker_sync_sem_wait(tThread * act, struct kerargs_sync_sem_wait *kap)
{
    tSync *syp;
    sync_t *sync;
    unsigned tls_flags;

    // Verify the sync exists (pass QRV_SYNC_INITIALIZER to stop auto-create)
    if ((syp = sync_lookup(sync = kap->sync, QRV_SYNC_INITIALIZER)) == NULL) {
        return ENOERROR;
    }

    // Verify it is a semaphore (Old libraries set this to zero);
    if (sync->owner != QRV_SYNC_SEM && sync->owner != 0) {
        return EINVAL;
    }


    // Is the semaphore available.
    if (sync->count > 0) {
        // Yes. Decrement and return.
        WR_PROBE_INT(act, &sync->count, 1);
        lock_kernel();

        --sync->count;
        act->timeout_flags = 0;
        return EOK;
    }

    // If a trywait was executed we don't block.
    if (kap->try) {
        return EAGAIN;
    }
    tls_flags = TLS_FLAGS_SAFE(act);
    lock_kernel();

    if (IMTO(act, STATE_SEM)) {
        return ETIMEDOUT;
    }

    if (PENDCAN(tls_flags)) {
        SETKIP_FUNC(act, act->process->canstub);
        return ENOERROR;
    }

    // Block waiting for the semaphore to be posted.
    act->state = STATE_SEM;
    _TRACE_TH_EMIT_STATE(act, SEM)
        block();
    act->blocked_on = (void *) syp;
    act->args.mu.owner = 0;
    pril_add(&syp->waiting, act);
    return EOK;
}


int kdecl ker_sync_sem_post(tThread * act, struct kerargs_sync_sem_post *kap)
{
    tSync *syp;
    sync_t *sync;

    // Verify the sync exists (pass QRV_SYNC_INITIALIZER to stop auto-create)
    if ((syp = sync_lookup(sync = kap->sync, QRV_SYNC_INITIALIZER)) == NULL) {
        return ENOERROR;
    }

    // Verify it is a semaphore (Old libraries set this to zero);
    if (sync->owner != QRV_SYNC_SEM && sync->owner != 0) {
        return EINVAL;
    }

    WR_PROBE_INT(act, &sync->count, 1);   // Touch it before locking the kernel.
    lock_kernel();

    // Get a waiting thread and and make it ready.
    if (pril_first(&syp->waiting) != NULL) {
        sync_wakeup(syp, 0);
    } else {
        // @@@ Should verify a write fault
        ++sync->count;        // Nobody woke up so increment count
    }
    return EOK;
}
