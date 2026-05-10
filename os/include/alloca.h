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
 *  alloca.h: Allocate memory from the stack.
 *

 */

#ifndef _ALLOCA_H_INCLUDED
#define _ALLOCA_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS

extern size_t __stackavail(void);

#undef alloca

#define __ALLOCA_ALIGN( s )   (((size_t)(s)+(sizeof(_Uint64t)-1)) & ~(sizeof(_Uint64t)-1))

#if defined(__GNUC__) || defined(__INTEL_COMPILER)
extern void *__builtin_alloca(unsigned long __size);
#define _alloca(s)	__builtin_alloca(s)
#else
#error not configured for system
#endif

#define alloca(s)	(((__ALLOCA_ALIGN(s)+128)<__stackavail())?_alloca(s):0)
#define __alloca(s)	_alloca(s)

__END_DECLS
#endif
