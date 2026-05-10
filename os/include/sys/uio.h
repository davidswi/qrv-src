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
 *  uio.h
 *
 */

#ifndef __UIO_H_INCLUDED
#define __UIO_H_INCLUDED

#ifndef __PLATFORM_H_INCLUDED
#include <sys/platform.h>
#endif

#if defined(__EXT_UNIX_MISC)
#define UIO_MAXIOV   1024       /* max 1K of iov's */
#define UIO_SMALLIOV    8       /* 8 on stack, else malloc */
#endif

struct iovec;

__BEGIN_DECLS

extern ssize_t readv(int __fildes, const struct iovec *__iov, int __nparts);
extern ssize_t writev(int __fildes, const struct iovec *__iov, int __nparts);

#if defined(__EXT_QNX)
extern ssize_t  _readxv(int __fd, struct iovec *__iovec, int __nparts, unsigned __xtype, void *__xdata, size_t __xdatalen, size_t __nbytes);
extern ssize_t  _writexv(int __fd, struct iovec *__iovec, int __nparts, unsigned __xtype, void *__xdata, size_t __xdatalen, size_t __nbytes);
#endif

__END_DECLS

#endif
