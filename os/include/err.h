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
 *  err.h
 *

 */
#ifndef _ERR_H_INCLUDED
#define	_ERR_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

__BEGIN_DECLS
 extern void err __P((int, const char *, ...))
    __attribute__((__noreturn__, __format__(__printf__, 2, 3)));
extern void verr __P((int, const char *, va_list))
    __attribute__((__noreturn__, __format__(__printf__, 2, 0)));
extern void errx __P((int, const char *, ...))
    __attribute__((__noreturn__, __format__(__printf__, 2, 3)));
extern void verrx __P((int, const char *, va_list))
    __attribute__((__noreturn__, __format__(__printf__, 2, 0)));
extern void warn __P((const char *, ...))
    __attribute__((__format__(__printf__, 1, 2)));
extern void vwarn __P((const char *, va_list))
    __attribute__((__format__(__printf__, 1, 0)));
extern void warnx __P((const char *, ...))
    __attribute__((__format__(__printf__, 1, 2)));
extern void vwarnx __P((const char *, va_list))
    __attribute__((__format__(__printf__, 1, 0)));
__END_DECLS
#endif
