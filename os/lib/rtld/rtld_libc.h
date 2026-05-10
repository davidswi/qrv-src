/*
 * QRV-OS adaptation of FreeBSD's rtld_libc.h
 *
 * In FreeBSD, rtld avoids libc by redirecting standard C functions to
 * __sys_* direct syscall stubs.  In QRV-OS, the kernel uses message
 * passing instead of syscall numbers, so we redirect to our own
 * qrv_rtld_* wrappers declared in qrv_syscalls.h.
 *
 * These wrappers are thin shims that call into QRV's own libc
 * implementations (open, close, read, write, mmap, etc.), which are
 * statically linked into the rtld binary.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _RTLD_LIBC_H_
#define _RTLD_LIBC_H_

#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>

#include "qrv_syscalls.h"

/*
 * Avoid dependencies on libthr (used by closedir/opendir/readdir).
 * QRV-OS does not have libthr; threads are managed by the microkernel.
 */
#define __isthreaded 0
#define _pthread_mutex_lock(mtx)    (void)0
#define _pthread_mutex_unlock(mtx)  (void)0
#define _pthread_mutex_destroy(mtx) (void)0

/*
 * Redirect standard POSIX functions to QRV rtld wrappers.
 *
 * FreeBSD's rtld uses __sys_* naming for direct syscalls.  We map
 * both the __sys_* names and the standard names to our qrv_rtld_*
 * implementations, which use QRV message passing internally.
 */

/* --- File I/O --- */
#define __sys_open(path, ...)           qrv_rtld_open(path, __VA_ARGS__)
#define __sys_close(fd)                 qrv_rtld_close(fd)
#define __sys_read(fd, buf, n)          qrv_rtld_read(fd, buf, n)
#define __sys_write(fd, buf, n)         qrv_rtld_write(fd, buf, n)
#define __sys_pread(fd, buf, n, off)    qrv_rtld_pread(fd, buf, n, off)
#define __sys_fstat(fd, sb)             qrv_rtld_fstat(fd, sb)
#define __sys_fcntl(fd, cmd, arg)       qrv_rtld_fcntl(fd, cmd, arg)

/*
 * openat / fstatat: FreeBSD rtld uses these for fdlopen() and
 * file-descriptor-relative lookups.  Map to our stubs for now.
 */
#define __sys_openat(dirfd, path, flags, ...) \
    qrv_rtld_openat(dirfd, path, flags, ##__VA_ARGS__)
#define __sys_fstatat(dirfd, path, sb, flags) \
    qrv_rtld_fstatat(dirfd, path, sb, flags)

/* getcwd */
#define __sys___getcwd(buf, size)       qrv_rtld_getcwd(buf, size)

/* --- Signals --- */
#define __sys_sigprocmask(how, set, oset) \
    qrv_rtld_sigprocmask(how, set, oset)

/* --- Thread identity (FreeBSD thr_self / thr_kill) --- */
#define __sys_thr_self(idp)             qrv_rtld_thr_self(idp)
#define __sys_thr_kill(tid, sig)        qrv_rtld_thr_kill(tid, sig)

/* --- Process control --- */
#define __sys_exit(status)              qrv_rtld_exit(status)

/*
 * Redirect the standard POSIX names used throughout rtld.c
 * (same approach as FreeBSD's rtld_libc.h).
 */
#define close(fd)               qrv_rtld_close(fd)
#define _close(fd)              qrv_rtld_close(fd)
#define exit(status)            qrv_rtld_exit(status)
#define _exit(status)           qrv_rtld_exit(status)
#define fcntl(fd, cmd, arg)     qrv_rtld_fcntl(fd, cmd, arg)
#define _fcntl(fd, cmd, arg)    qrv_rtld_fcntl(fd, cmd, arg)
#define _fstat(fd, sb)          qrv_rtld_fstat(fd, sb)
#define open(path, ...)         qrv_rtld_open(path, __VA_ARGS__)
#define pread(fd, buf, n, off)  qrv_rtld_pread(fd, buf, n, off)
#define read(fd, buf, n)        qrv_rtld_read(fd, buf, n)
#define sigprocmask(how, set, oset) \
    qrv_rtld_sigprocmask(how, set, oset)
#define strerror(err)           rtld_strerror(err)
#define _write(fd, buf, n)      qrv_rtld_write(fd, buf, n)
#define write(fd, buf, n)       qrv_rtld_write(fd, buf, n)

/*
 * Redirect errno to use rtld's own private storage (__error() in
 * qrv_rtld_stubs.c) instead of the libc __get_errno_ptr() which
 * would generate a PLT call — fatal during self-relocation when
 * .got.plt entries have not yet been resolved.
 */
int *__error(void);
#undef errno
#define errno (*__error())
#define __get_errno_ptr __error

/*
 * Prevent any accidental use of __libc_interposing (FreeBSD concept
 * that does not exist in QRV-OS).
 */
#define __libc_interposing  error_must_not_use_this_variable_inside_rtld

/*
 * FreeBSD-compatible declarations used by rtld.c
 */
extern char *__progname;
const char *_getprogname(void);
int __getosreldate(void);
const char *rtld_strerror(int errnum);

#endif                          /* _RTLD_LIBC_H_ */
