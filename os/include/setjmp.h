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
 *  setjmp.h
 *

 */
#ifndef _SETJMP_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#if !defined(__cplusplus) || defined(_STD_USING) || defined(_GLOBAL_USING)
#define _SETJMP_H_INCLUDED
#endif

#ifndef _SETJMP_H_DECLARED
#define _SETJMP_H_DECLARED


__BEGIN_DECLS

typedef struct _jmp_buf {
    union {
        unsigned int __savearea[__JMPBUFSIZE];
        __jmpbufalign __alignment;
    } __jmpbuf_un;
    int __flg;
    long __msk[2];
} jmp_buf[1];

extern int _setjmp(jmp_buf __env);
extern void _longjmp(jmp_buf __env, int __val) __attribute__((__noreturn__));

extern void longjmp(jmp_buf __env, int __val) __attribute__((__noreturn__));
#if defined(__EXT_POSIX1_200112)
/*
 * POSIX requires a setjmp() function prototype but suppressing the macro
 * definition or defining an external identifier with the name setjmp
 * will cause undefined behaviour
 */
extern int setjmp(jmp_buf);
extern int sigsetjmp(jmp_buf __env, int __msk);
#endif

typedef jmp_buf sigjmp_buf;
extern void __sigjmp_prolog(sigjmp_buf __env, int __msk);
extern void siglongjmp(sigjmp_buf __env, int __val) __attribute__((__noreturn__));

#define sigsetjmp(__env, __msk)	(__sigjmp_prolog((__env), (__msk)), _setjmp(__env))
#define setjmp(__env)		sigsetjmp(__env, 1)
#define longjmp(__env, __val)	siglongjmp((__env), (__val))

__END_DECLS
#endif
#ifdef _STD_USING
    using std::jmp_buf;
#endif                          /* _STD_USING */

#endif
