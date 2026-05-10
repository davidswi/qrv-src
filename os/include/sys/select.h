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
 *  sys/select.h
 *

 */

#ifndef __SELECT_H_INCLUDED
#define __SELECT_H_INCLUDED

#ifndef _LIMITS_H_INCLUDED
#include <limits.h>
#endif

#ifndef _SYS_TIME_H_
#include <sys/time.h>
#endif

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

typedef int	__fd_mask;

#define __NFDBITS       ((int)(sizeof(__fd_mask) * CHAR_BIT))

#ifndef FD_SETSIZE
 #define FD_SETSIZE 256
#endif

typedef struct fd_set {
    __fd_mask fds_bits[(FD_SETSIZE + __NFDBITS - 1) / __NFDBITS];
} fd_set;

#define FD_SET(fd, p)   ((p)->fds_bits[(fd)/__NFDBITS] |= \
                (1 << ((fd) % __NFDBITS)))

#define FD_CLR(fd, p)   ((p)->fds_bits[(fd)/__NFDBITS] &= \
                ~(1 << ((fd) % __NFDBITS)))

#define FD_ISSET(fd, p) ((p)->fds_bits[(fd)/__NFDBITS] & \
                (1 << ((fd) % __NFDBITS)))

#define FD_ZERO(p)  memset((p), 0, sizeof *(p))


__BEGIN_DECLS
struct timeval;
extern int select(int __nfds, fd_set *__readfds, fd_set *__writefds, fd_set *__errorfds, struct timeval *__timeout);

#if defined(__EXT_UNIX_MISC)
typedef __fd_mask	fd_mask;
#define NFDBITS		__NFDBITS
#endif

#ifndef __MEMSET_DEFINED
#define __MEMSET_DEFINED

#endif

__END_DECLS

#endif
