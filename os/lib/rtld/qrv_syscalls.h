/*
 * QRV-OS rtld syscall shim declarations.
 *
 * These functions provide the I/O, memory, signal, and process
 * primitives that the FreeBSD rtld-elf expects.  Each one wraps
 * a QRV-OS libc function that uses microkernel message passing.
 *
 * The rtld binary is statically linked with a minimal libc subset,
 * so these wrappers call the real QRV functions directly.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef _QRV_SYSCALLS_H
#define _QRV_SYSCALLS_H

#include <sys/types.h>
#include <sys/stat.h>
#include <signal.h>

/* --- File I/O --- */
int qrv_rtld_open(const char *path, int flags, ...);
int qrv_rtld_close(int fd);
ssize_t qrv_rtld_read(int fd, void *buf, size_t nbytes);
ssize_t qrv_rtld_write(int fd, const void *buf, size_t nbytes);
ssize_t qrv_rtld_pread(int fd, void *buf, size_t nbytes, off_t offset);
int qrv_rtld_fstat(int fd, struct stat *sb);
int qrv_rtld_fcntl(int fd, int cmd, ...);

/* openat / fstatat (for fdlopen and fd-relative paths) */
int qrv_rtld_openat(int dirfd, const char *path, int flags, ...);
int qrv_rtld_fstatat(int dirfd, const char *path, struct stat *sb, int flags);

/* getcwd */
int qrv_rtld_getcwd(char *buf, size_t size);

/* --- Memory management --- */
void *qrv_rtld_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t offset);
int qrv_rtld_mprotect(void *addr, size_t len, int prot);
int qrv_rtld_munmap(void *addr, size_t len);

/* --- Process control --- */
void qrv_rtld_exit(int status) __attribute__((noreturn));
pid_t qrv_rtld_getpid(void);

/* --- Signals --- */
int qrv_rtld_sigprocmask(int how, const sigset_t * set, sigset_t * oset);

/* --- Thread identity (FreeBSD thr_self / thr_kill equivalents) --- */
int qrv_rtld_thr_self(long *idp);
int qrv_rtld_thr_kill(long tid, int sig);

#endif                          /* _QRV_SYSCALLS_H */
