/*
 * QRV-OS rtld syscall shim implementations.
 *
 * Each function is a thin wrapper around the corresponding QRV-OS
 * libc primitive.  The rtld binary is statically linked with a
 * minimal libc subset, so these call the real QRV functions which
 * use microkernel message passing (MsgSend / MsgSendnc).
 *
 * For the initial port, the wrappers are intentionally simple.
 * Functions that don't have a QRV libc equivalent yet are stubbed.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "qrv_syscalls.h"

#include <stdarg.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <share.h>

#include <sys/qrv_core.h>
#include <sys/iomsg.h>
#include <sys/memmsg.h>
#include <sys/mman.h>
#include <sys/storage.h>

/*
 * AT_FDCWD: "current working directory" sentinel for *at() functions.
 * QRV-OS does not define this yet; use the POSIX standard value.
 */
#ifndef AT_FDCWD
#define AT_FDCWD (-100)
#endif

/*
 * Forward declarations of QRV libc functions that we call.
 * These are linked in from the minimal libc subset.
 */
extern int _vopen(const char *path, int oflag, int sflag, va_list ap);
extern void *mmap64(void *addr, size_t len, int prot, int flags, int fd, off64_t off);
extern int ThreadDestroyAll_r(void);

/* ------------------------------------------------------------------ */
/* File I/O                                                           */
/* ------------------------------------------------------------------ */

int qrv_rtld_open(const char *path, int flags, ...)
{
    va_list ap;
    int fd;

    va_start(ap, flags);
    fd = _vopen(path, flags, SH_DENYNO, ap);
    va_end(ap);
    return fd;
}

int qrv_rtld_close(int fd)
{
    io_close_t msg;
    int ret, err;

    msg.i.type = _IO_CLOSE;
    msg.i.combine_len = sizeof msg.i;
    if ((ret = MsgSend(fd, &msg.i, sizeof msg.i, 0, 0)) != -1 || errno != EINTR) {
        if ((err = ConnectDetach_r(fd)) == EOK)
            return ret;
        if (ret != -1)
            errno = err;
    }
    return -1;
}

ssize_t qrv_rtld_read(int fd, void *buf, size_t nbytes)
{
    io_read_t msg;

    msg.i.type = _IO_READ;
    msg.i.combine_len = sizeof msg.i;
    msg.i.nbytes = nbytes;
    msg.i.xtype = _IO_XTYPE_NONE;
    msg.i.zero = 0;
    return MsgSend(fd, &msg.i, sizeof msg.i, buf, nbytes);
}

ssize_t qrv_rtld_write(int fd, const void *buf, size_t nbytes)
{
    io_write_t msg;
    iov_t iov[2];

    msg.i.type = _IO_WRITE;
    msg.i.combine_len = sizeof msg.i;
    msg.i.xtype = _IO_XTYPE_NONE;
    msg.i.nbytes = (_Int32t) nbytes;
    msg.i.zero = 0;
    SETIOV(iov + 0, &msg.i, sizeof msg.i);
    SETIOV(iov + 1, buf, nbytes);
    return MsgSendv(fd, iov, 2, 0, 0);
}

ssize_t qrv_rtld_pread(int fd, void *buf, size_t nbytes, off_t offset)
{
    /*
     * pread: send _IO_READ with _IO_XTYPE_OFFSET to avoid changing
     * the file descriptor's seek position.
     */
    struct {
        io_read_t rd;
        struct _xtype_offset xoff;
    } msg;

    msg.rd.i.type = _IO_READ;
    msg.rd.i.combine_len = sizeof msg.rd.i + sizeof msg.xoff;
    msg.rd.i.nbytes = nbytes;
    msg.rd.i.xtype = _IO_XTYPE_OFFSET;
    msg.rd.i.zero = 0;
    msg.xoff.offset = offset;
    return MsgSend(fd, &msg, sizeof msg, buf, nbytes);
}

int qrv_rtld_fstat(int fd, struct stat *sb)
{
    io_stat_t msg;

    msg.i.type = _IO_STAT;
    msg.i.combine_len = sizeof msg.i;
    msg.i.zero = 0;
    if (MsgSendnc(fd, &msg.i, sizeof msg.i, sb, sizeof *sb) == -1)
        return -1;
    /* Basic overflow check (QRV-OS is LP64, so this is rare) */
    if (sb->st_size < 0) {
        errno = EOVERFLOW;
        return -1;
    }
    return 0;
}

int qrv_rtld_fcntl(int fd, int cmd, ...)
{
    /* TODO: proper fcntl() — for rtld, the main use is O_CLOEXEC.
     * Stub: pretend success for F_SETFD, return 0 for F_GETFD. */
    va_list ap;
    int arg;

    va_start(ap, cmd);
    arg = va_arg(ap, int);
    va_end(ap);

    switch (cmd) {
    case F_GETFD:
        return 0;
    case F_SETFD:
        /* TODO: implement close-on-exec */
        return 0;
    default:
        errno = EINVAL;
        return -1;
    }
    (void) arg;
}

int qrv_rtld_openat(int dirfd, const char *path, int flags, ...)
{
    /* openat: fall through to open() for AT_FDCWD, ENOSYS otherwise. */
    if (dirfd == AT_FDCWD) {
        va_list ap;
        int fd;

        va_start(ap, flags);
        fd = _vopen(path, flags, SH_DENYNO, ap);
        va_end(ap);
        return fd;
    }
    errno = ENOSYS;
    return -1;
}

int qrv_rtld_fstatat(int dirfd, const char *path, struct stat *sb, int flags)
{
    (void) flags;
    if (dirfd == AT_FDCWD) {
        int fd = qrv_rtld_open(path, O_RDONLY | O_CLOEXEC);
        if (fd == -1)
            return -1;
        int ret = qrv_rtld_fstat(fd, sb);
        qrv_rtld_close(fd);
        return ret;
    }
    errno = ENOSYS;
    return -1;
}

int qrv_rtld_getcwd(char *buf, size_t size)
{
    /* TODO: proper getcwd() — return "/" as safe default for rtld. */
    if (size < 2) {
        errno = ERANGE;
        return -1;
    }
    buf[0] = '/';
    buf[1] = '\0';
    return 0;
}

/* ------------------------------------------------------------------ */
/* Memory management                                                  */
/* ------------------------------------------------------------------ */

void *qrv_rtld_mmap(void *addr, size_t len, int prot, int flags, int fd, off_t offset)
{
    return mmap64(addr, len, prot, flags, fd, (off64_t) offset);
}

int qrv_rtld_mprotect(void *addr, size_t len, int prot)
{
    mem_ctrl_t msg;

    msg.i.type = _MEM_CTRL;
    msg.i.subtype = _MEM_CTRL_PROTECT;
    msg.i.addr = (uintptr_t) addr;
    msg.i.len = len;
    msg.i.flags = (unsigned) prot;
    return MsgSendnc(MEMMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}

/*
 * Provide the standard names so that libc code compiled into
 * the rtld (rtld_malloc.c, etc.) resolves locally.
 */
int mprotect(void *addr, size_t len, int prot)
    __attribute__((alias("qrv_rtld_mprotect")));

int qrv_rtld_munmap(void *addr, size_t len)
{
    mem_ctrl_t msg;

    msg.i.type = _MEM_CTRL;
    msg.i.subtype = _MEM_CTRL_UNMAP;
    msg.i.addr = (uintptr_t) addr;
    msg.i.len = len;
    msg.i.flags = 0;
    return MsgSendnc(MEMMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}

int munmap(void *addr, size_t len)
    __attribute__((alias("qrv_rtld_munmap")));

/* ------------------------------------------------------------------ */
/* Process control                                                    */
/* ------------------------------------------------------------------ */

void qrv_rtld_exit(int status)
{
    /*
     * Destroy all threads in this process.  If that fails for
     * any reason, spin forever -- we must not return.
     */
    (void) status;
    ThreadDestroyAll_r();
    for (;;);                   /* NOTREACHED */
}

pid_t qrv_rtld_getpid(void)
{
    return __tls()->__pid;
}

/* ------------------------------------------------------------------ */
/* Signals                                                            */
/* ------------------------------------------------------------------ */

int qrv_rtld_sigprocmask(int how, const sigset_t *set, sigset_t *oset)
{
    /* No-op — signal subsystem eliminated */
    (void) how;
    (void) set;
    if (oset)
        memset(oset, 0, sizeof(*oset));
    return 0;
}

/* ------------------------------------------------------------------ */
/* Thread identity                                                    */
/* ------------------------------------------------------------------ */

int qrv_rtld_thr_self(long *idp)
{
    if (idp != NULL)
        *idp = (long) __tls()->__tid;
    return 0;
}

int qrv_rtld_thr_kill(long tid, int sig)
{
    /* No-op — signal subsystem eliminated */
    (void) tid;
    (void) sig;
    return 0;
}
