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

#ifndef _UCONTEXT_H_INCLUDED
#define _UCONTEXT_H_INCLUDED

//#include <sys/qrv_core.h>
#include <sys/platform.h>
#include <arch/context.h>

typedef struct __ucontext_t {
    struct __ucontext_t *uc_link;
    sigset_t uc_sigmask;
    stack_t uc_stack;
    mcontext_t uc_mcontext;
} tUContext;

__BEGIN_DECLS

#if 0
int	getcontext(ucontext_t *);
int	setcontext(const ucontext_t *);
void	makecontext(ucontext_t *, void (*)(), int, ...);
int	swapcontext(ucontext_t *, const ucontext_t *);
#endif

__END_DECLS
#endif
