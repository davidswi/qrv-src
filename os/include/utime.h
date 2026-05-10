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
 *  sys/utime.h utimbuf structure and prototypes
 *

 */
#ifndef _UTIME_H_INCLUDED
#define _UTIME_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

struct utimbuf {
    time_t actime;              /* access time */
    time_t modtime;             /* modification time */
};

__BEGIN_DECLS

/*
 *  POSIX 1003.1 Prototype
 */
#if defined(__EXT_QNX)
extern int futime(int __fildes, const struct utimbuf *__times);
#endif
extern int utime(const char *__path, const struct utimbuf *__times);

__END_DECLS
#endif
