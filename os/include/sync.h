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



/*
 *  sync.h
 *

 */
#ifndef _SYNC_H_INCLUDED
#define _SYNC_H_INCLUDED

#ifndef _PTHREAD_H_INCLUDED
#include <pthread.h>
#endif

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS

#if defined(__EXT_QNX)          /* not approved P1003.1j/D5 */
/* From posix 1003.1j D5 !!!!!!!!!!!!! USE pthread_* calls instead !!!!!!!!! */
/* Map these calls to the approved POSIX ones */
#define BARRIER_SERIAL_THREAD		PTHREAD_BARRIER_SERIAL_THREAD
#define BARRIER_INITIALIZER(__b)	PTHREAD_BARRIER_INITIALIZER(__b)
typedef pthread_barrierattr_t barrier_attr_t;
typedef pthread_barrier_t barrier_t;

#define barrier_attr_init(__a)				pthread_barrierattr_init(__a)
#define barrier_attr_destroy(__a)			pthread_barrierattr_destroy(__a)
#define barrier_attr_getpshared(__a, __f)	pthread_barrierattr_getpshared((__a), (__f))
#define barrier_attr_setpshared(__a, __f)	pthread_barrierattr_setpshared((__a), (__f))
#define barrier_destroy(__b)				pthread_barrier_destroy(__b)
#define barrier_init(__b, __a, __c)			pthread_barrier_init((__b), (__a), (__c))
#define barrier_wait(__b)					pthread_barrier_wait(__b)

typedef pthread_spinlock_t spinlock_t;

#define spin_init(__l)			pthread_spin_init((__l), PTHREAD_PROCESS_SHARED)
#define spin_destroy(__l)		pthread_spin_destroy(__l)
#define spin_lock(__l)			pthread_spin_lock(__l)
#define spin_trylock(__l)		pthread_spin_trylock(__l)
#define spin_unlock(__l)		pthread_spin_unlock(__l)

#endif

__END_DECLS
#endif
