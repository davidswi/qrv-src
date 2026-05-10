/*
 * Kernel-space mutex API.
 *
 * Wraps the same sync_t / pthread_mutex_t structure but provides a
 * kernel-specific namespace: mutex_init, mutex_destroy, mutex_lock,
 * mutex_unlock, mutex_trylock.
 *
 * Kernel mutexes are NOT registered in the kernel sync hash table,
 * so they must never enter the sync subsystem (SyncMutexLock_r /
 * SyncMutexUnlock_r).  On contention, the slow path spins + yields.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _KERNEL_KMUTEX_H
#define _KERNEL_KMUTEX_H

#include <pthread.h>
#include <smpxchg.h>

typedef pthread_mutex_t kmutex_t;

/*
 * Kernel mutexes use owner=0 (unlocked) instead of QRV_SYNC_INITIALIZER
 * (0xFFFFFFFF).  The latter forces the first lock through the kernel
 * sync subsystem for lazy registration, which needs memmgr.vaddr_to_memobj
 * — not available during early boot.  Kernel-internal mutexes don't need
 * sync registration.
 */
#define KMUTEX_INITIALIZER      { QRV_SYNC_NONRECURSIVE, 0 }
#define KMUTEX_RMUTEX_INIT      PTHREAD_RMUTEX_INITIALIZER

int mutex_init(kmutex_t *m, const pthread_mutexattr_t *attr);
void mutex_destroy(kmutex_t *m);
int mutex_lock(kmutex_t *m);
int mutex_unlock(kmutex_t *m);
int mutex_trylock(kmutex_t *m);

/*
 * Fast-path inline macros — just call the functions.
 * Kernel mutexes must never enter the sync subsystem, so the old
 * SyncMutexLock_r / SyncMutexUnlock_r fallbacks are gone.
 */
#define _kmutex_lock(__m)    mutex_lock(__m)
#define _kmutex_unlock(__m)  mutex_unlock(__m)

#endif /* _KERNEL_KMUTEX_H */
