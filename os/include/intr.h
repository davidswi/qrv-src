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
 *  intr.h    Interrupt handler definitions
 *

 */

#ifndef _INTR_H_INCLUDED
#define _INTR_H_INCLUDED

#ifndef __TYPES_H_INCLUDED
#include <sys/types.h>
#endif

#ifndef _TIME_H_INCLUDED
#include <time.h>
#endif

#ifndef _SIGNAL_H_INCLUDED
#include <signal.h>
#endif

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

typedef int intr_t;

#define _POSIX_INTR_CONNECT_MAX			32

#define INTR_HANDLED_NOTIFY			0
#define INTR_HANDLED_DO_NOT_NOTIFY		1
#define INTR_NOT_HANDLED			2

__BEGIN_DECLS
extern int intr_capture(intr_t __intr, int (*intr_handler)(volatile void *__area),
                            volatile void *__area, size_t __areasize);
extern int intr_lock(intr_t __intr);
extern int intr_release(intr_t __intr, int (*intr_handler)(volatile void *__area));
extern int intr_timed_wait(int __flags, const struct timespec *__timeout);
extern int intr_unlock(intr_t __intr);

__END_DECLS
#endif
