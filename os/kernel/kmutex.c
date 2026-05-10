/*
 * Kernel-space mutex implementation.
 *
 * Same logic as pthread_mutex_{lock,unlock,trylock} but with kernel
 * namespace (mutex_lock, mutex_unlock, mutex_trylock).  These use
 * direct SMP atomics on the fast path.
 *
 * Kernel mutexes are initialized with owner=0 (not QRV_SYNC_INITIALIZER),
 * so they are never registered in the kernel sync hash table.  On
 * contention the slow path spins + yields instead of entering the
 * sync subsystem (SyncMutexLock_r), which would fail with EINVAL
 * because no sync object exists — and would also fail across
 * process boundaries (e.g. a loader thread of pid N contending with
 * a taskman pool thread of pid 1).
 *
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <errno.h>
#include <string.h>
#include <kmutex.h>
#include <sys/qrv_core.h>
#include <cpu_inline.h>
#include "ksymtab.h"

#define mem_barrier() __cpu_membarrier()

static inline struct _thread_local_storage *LIBC_TLS(void)
{
    void *tls;
    __asm__ ("mv %0, tp" : "=r" (tls));
    return (struct _thread_local_storage *)tls;
}

int
mutex_init(kmutex_t *m, const pthread_mutexattr_t *attr)
{
    /*
     * Runtime-initialise a kernel mutex to "unlocked, ready to use".
     *
     * Both static initialiser constants defined in the public header
     * (KMUTEX_INITIALIZER / KMUTEX_RMUTEX_INIT = PTHREAD_RMUTEX_INITIALIZER)
     * use QRV_SYNC_INITIALIZER (-1) for the owner field -- that sentinel
     * is meant for statically-initialised user-space pthreads, where the
     * first SyncMutexLock_r kercall registers the sync on demand.
     * Kernel mutexes never enter the sync hash (see header comment at
     * the top of this file), so they must start with owner == 0 or the
     * spin-CAS in mutex_lock() will loop forever waiting for the sentinel
     * to become zero.
     */
    m->owner = 0;
    m->count = (attr && (attr->flags & PTHREAD_RECURSIVE_MASK))
             ? 0                          /* recursive */
             : QRV_SYNC_NONRECURSIVE;     /* non-recursive */
    return EOK;
}

void
mutex_destroy(kmutex_t *m)
{
    m->owner = QRV_SYNC_DESTROYED;
    m->count = 0;
}

int
mutex_lock(kmutex_t *mutex)
{
    unsigned long id = LIBC_TLS()->__owner;

    /* Fast path: not priority ceiling, try atomic CAS */
    if (!(mutex->count & QRV_SYNC_PRIOCEILING)) {
        if (__mutex_smp_cmpxchg(&mutex->owner, 0, id) == 0) {
            ++mutex->count;
            return EOK;
        }
    }

    /* Recursive? */
    if ((mutex->owner & ~QRV_SYNC_WAITING) == id) {
        if ((mutex->count & QRV_SYNC_NONRECURSIVE) == 0) {
            if ((mutex->count & QRV_SYNC_COUNTMASK) == QRV_SYNC_COUNTMASK)
                return EAGAIN;
            ++mutex->count;
            return EOK;
        }
        if ((mutex->count & QRV_SYNC_NOERRORCHECK) == 0)
            return EDEADLK;
    }

    /*
     * Contended — spin + yield.  Kernel mutexes have no sync object
     * in the kernel hash, so SyncMutexLock_r cannot be used here.
     */
    while (__mutex_smp_cmpxchg(&mutex->owner, 0, id) != 0)
        SchedYield_r();

    ++mutex->count;
    return EOK;
}

int
mutex_unlock(kmutex_t *mutex)
{
    if ((mutex->owner & ~QRV_SYNC_WAITING) == LIBC_TLS()->__owner) {
        if (--mutex->count <= 0 ||
            (mutex->count & QRV_SYNC_COUNTMASK) == 0) {
            mem_barrier();
            __mutex_smp_xchg(&mutex->owner, 0);
        }
        return EOK;
    }
    return EPERM;
}

int
mutex_trylock(kmutex_t *mutex)
{
    unsigned long owner, id = LIBC_TLS()->__owner;
    int ret;

    if ((owner = __mutex_smp_cmpxchg(&mutex->owner, 0, id)) == 0) {
        ++mutex->count;
        return EOK;
    }

    /* Recursive and locked by me? */
    if ((mutex->count & QRV_SYNC_NONRECURSIVE) == 0) {
        if ((owner & ~QRV_SYNC_WAITING) == id) {
            ++mutex->count;
            return EOK;
        }
    }

    /* Static initialized — immediate timeout so no thread blocks */
    if (owner == QRV_SYNC_INITIALIZER) {
        (void)TimerTimeout_r(CLOCK_REALTIME, QRV_TIMEOUT_MUTEX,
                             NULL, NULL, NULL);
        if ((ret = SyncMutexLock_r((sync_t *)mutex)) != EOK)
            return (ret == ETIMEDOUT) ? EBUSY : ret;
        ++mutex->count;
        return EOK;
    }

    if (mutex->owner == QRV_SYNC_DESTROYED)
        return EINVAL;

    return EBUSY;
}

EXPORT_SYMBOL(mutex_init);
EXPORT_SYMBOL(mutex_destroy);
EXPORT_SYMBOL(mutex_lock);
EXPORT_SYMBOL(mutex_unlock);
EXPORT_SYMBOL(mutex_trylock);
