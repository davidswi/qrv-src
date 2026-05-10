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
 *  libgen.h: General file functions
 *

 */
#ifndef _LIBGEN_H_INCLUDED
#define _LIBGEN_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS
#if defined(__EXT_POSIX2)
extern char *basename(char *__fname);
extern char *dirname(char *__fname);
#endif

extern char *pathfind_r(__const char *__path, __const char *__name, __const char *__mode,
                            char *__buff, const size_t __buff_size);

#define WAITFOR_CHECK_CONTINUE	-1
#define WAITFOR_CHECK_ABORT	-2
extern int waitfor(__const char *__path, int __delay_ms, int __poll_ms);
extern int _waitfor(__const char *__path, int __delay_ms, int __poll_ms,
                    int (*__checkfunc)(__const char *, void *), void *__handle);

#if defined(__EXT_UNIX_MISC)
extern int eaccess(__const char *__path, int __mode);
extern char *pathfind(__const char *__path, __const char *__name, __const char *__mode);
#endif

__END_DECLS
#endif
