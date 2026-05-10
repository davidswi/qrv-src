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
 *  atomic.h
 *

 */

#ifndef _ATOMIC_H_INCLUDED
#define _ATOMIC_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS extern void atomic_add(volatile unsigned *__loc, unsigned __incr);
extern void atomic_clr(volatile unsigned *__loc, unsigned __bits);
extern void atomic_set(volatile unsigned *__loc, unsigned __bits);
extern void atomic_sub(volatile unsigned *__loc, unsigned __decr);
extern void atomic_toggle(volatile unsigned *__loc, unsigned __bits);

/*
 * These return the previous value of '*__loc', but may be slower than
 * the above functions on some machines. Don't use them unless you
 * need the return value.
 */
extern unsigned atomic_add_value(volatile unsigned *__loc, unsigned __incr);
extern unsigned atomic_clr_value(volatile unsigned *__loc, unsigned __bits);
extern unsigned atomic_set_value(volatile unsigned *__loc, unsigned __bits);
extern unsigned atomic_sub_value(volatile unsigned *__loc, unsigned __decr);
extern unsigned atomic_toggle_value(volatile unsigned *__loc, unsigned __bits);

/*
 * 64-bit variants (LP64).
 */
extern void atomic_add_64(volatile unsigned long *__loc, unsigned long __incr);
extern void atomic_clr_64(volatile unsigned long *__loc, unsigned long __bits);
extern void atomic_set_64(volatile unsigned long *__loc, unsigned long __bits);
extern void atomic_sub_64(volatile unsigned long *__loc, unsigned long __decr);
extern void atomic_toggle_64(volatile unsigned long *__loc, unsigned long __bits);

extern unsigned long atomic_add_value_64(volatile unsigned long *__loc, unsigned long __incr);
extern unsigned long atomic_clr_value_64(volatile unsigned long *__loc, unsigned long __bits);
extern unsigned long atomic_set_value_64(volatile unsigned long *__loc, unsigned long __bits);
extern unsigned long atomic_sub_value_64(volatile unsigned long *__loc, unsigned long __decr);
extern unsigned long atomic_toggle_value_64(volatile unsigned long *__loc, unsigned long __bits);

__END_DECLS
#endif
