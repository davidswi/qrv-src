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

#include "pageman.h"

//RUSH3: Should we stick with the one condvar, or have one per aspace?
//RUSH3: Having only one reduces the number of sync objects that the
//RUSH3: kernel has to keep track of, at the cost of possibly more procnto
//RUSH3: threads waking up when we pthread_cond_broadcast(). On the other
//RUSH3: hand, we probably don't have too many times where we have multiple
//RUSH3: threads blocked waiting for multiple aspaces.

//RUSH3: However, if we _do_ use one condvar per aspace, we can keep track
//RUSH3: if there are any threads requesting R/W locks (similar to
//RUSH3: _PROMOTE_REQ) and use that information in the unlock code to
//RUSH3: sometimes do a pthread_cond_signal() rather than broadcast
//RUSH3: (when there are write requests, but no read). That would allow us
//RUSH3: to avoid waking up a whack of threads for no purpose.

static kmutex_t mm_mux = KMUTEX_INITIALIZER;
static pthread_cond_t mm_cond = PTHREAD_COND_INITIALIZER;


/*
 * R/W lock
 * we use a single 32-bit unsigned for this.
 * the bottom 28 bits are used as reader count
 * top bits are a writer lock and promotion request
 *
 * The lock makes no attempt at fairness, and probably should not be used for
 * heavily contested resources.
 *
 */

#define _RLOCK_MASK			0x0fffffffU
#define _WLOCK_BIT			0x10000000U
#define _PROMOTE_REQ		0x20000000
#define _PENDING			0x80000000U


int rdecl proc_rlock_adp(tProcess * prp)
{
    tAddress *adp = prp->memory;
    int r;

    if (adp == NULL)
        return -1;

    r = mutex_lock(&mm_mux);
    CRASHCHECK(r != EOK);
    //RUSH3: Should this wait for the _PROMOTE_REQ bit to be off as well?
    while (adp->rwlock.lock & _WLOCK_BIT) {
        adp->rwlock.lock |= _PENDING;
        r = pthread_cond_wait(&mm_cond, &mm_mux);
        CRASHCHECK(r != EOK);
        CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
    }

    adp->rwlock.lock++;
    if (adp->rwlock.lock & _WLOCK_BIT)
        crash();

    CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
    r = mutex_unlock(&mm_mux);
    CRASHCHECK(r != EOK);
    return 0;
}


int rdecl proc_wlock_adp(tProcess * prp)
{
    tAddress *adp = prp->memory;
    int r;

    if (adp == NULL)
        return -1;

    r = mutex_lock(&mm_mux);
    CRASHCHECK(r != EOK);
    while (adp->rwlock.lock != 0) {
        adp->rwlock.lock |= _PENDING;
        r = pthread_cond_wait(&mm_cond, &mm_mux);
        CRASHCHECK(r != EOK);
        CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
    }
    adp->rwlock.lock = _WLOCK_BIT;

    CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
    r = mutex_unlock(&mm_mux);
    CRASHCHECK(r != EOK);
    return 0;
}


int rdecl proc_rlock_promote_adp(tProcess * prp)
{
    int r;
    int ret;
    tAddress *adp = prp->memory;

    if (adp == NULL)
        return -1;

    r = mutex_lock(&mm_mux);
    CRASHCHECK(r != EOK);

    if (adp->rwlock.lock & _PROMOTE_REQ) {
        ret = -1;
    } else {
        adp->rwlock.lock |= _PROMOTE_REQ;
        adp->rwlock.lock--;
        while ((adp->rwlock.lock & (_WLOCK_BIT | _RLOCK_MASK)) != 0) {
            adp->rwlock.lock |= _PENDING;
            r = pthread_cond_wait(&mm_cond, &mm_mux);
            CRASHCHECK(r != EOK);
            CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
        }
        adp->rwlock.lock = _WLOCK_BIT;
        ret = 0;
    }

    CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
    r = mutex_unlock(&mm_mux);
    CRASHCHECK(r != EOK);
    return ret;
}

int rdecl proc_unlock_adp(tProcess * prp)
{
    tAddress *adp = prp->memory;
    unsigned locked;

    if (adp == NULL)
        return 0;

    adp->fault_owner = 0;
    mutex_lock(&mm_mux);

    locked = adp->rwlock.lock;
    if (locked & _WLOCK_BIT) {
        locked &= ~_WLOCK_BIT;
    } else {
        unsigned count = (locked & _RLOCK_MASK);

        if (count != 0) {
            locked = (locked & ~_RLOCK_MASK) | (count - 1);
        }
        CRASHCHECK(adp->fault_owner != 0);
    }
    if ((locked & (_WLOCK_BIT | _RLOCK_MASK | _PENDING)) == _PENDING) {
        locked &= ~_PENDING;
        pthread_cond_broadcast(&mm_cond);
    }
    adp->rwlock.lock = locked;

    CRASHCHECK((mm_mux.owner & ~QRV_SYNC_WAITING) != __tls()->__owner);
    mutex_unlock(&mm_mux);
    return 0;
}

void rdecl proc_lock_owner_mark(tProcess * prp)
{
    tAddress *adp;

    adp = prp->memory;
    CRASHCHECK(!(adp->rwlock.lock & _WLOCK_BIT));
    if (adp->fault_owner == 0) {
        adp->fault_owner = __tls()->__owner;
    }

}

int rdecl proc_lock_owner_check(tProcess * prp, pid_t pid, unsigned tid)
{
    return prp->memory->fault_owner == (unsigned)KerextSyncOwner(pid, (int)tid);
}


void rdecl memobj_lock(tPathMgrObject * obp)
{
    pathmgr_object_clone(obp);
    proc_mux_lock(&obp->mem.mm.mux);
}

int rdecl memobj_cond_lock(tPathMgrObject * obp)
{
    struct proc_mux_lock **ml = &obp->mem.mm.mux;

    if (proc_mux_haslock(ml, 0))
        return 1;
    pathmgr_object_clone(obp);
    proc_mux_lock(ml);
    return 0;
}


void rdecl memobj_unlock(tPathMgrObject * obp)
{
    VERIFY_OBJ_LOCK(obp);
    proc_mux_unlock(&obp->mem.mm.mux);
    pathmgr_object_done(obp);
}
