/*
 * QRV-OS rtld stubs for FreeBSD-specific interfaces.
 *
 * FreeBSD's rtld.c references various libc internals and BSD-specific
 * functions that do not exist (and will never exist) in QRV-OS.
 * This file provides minimal stubs so the rtld port compiles and
 * links without pulling in large swathes of FreeBSD libc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <sys/types.h>
#include <sys/stat.h>
#include <sys/storage.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stddef.h>
#include <string.h>

/* ------------------------------------------------------------------ */
/* sys_nerr / sys_errlist / __signalstub (libc symbols needed by      */
/* R_RISCV_64 relocations — must be defined so reloc_non_plt          */
/* succeeds, otherwise init_pltgot/reloc_plt are never reached)       */
/* ------------------------------------------------------------------ */

const int sys_nerr = 0;
const char *const sys_errlist[] = { NULL };

/* __signalstub removed — signal subsystem eliminated */

/* ------------------------------------------------------------------ */
/* Kernel console trace (syscall 3, __KER_DBGPRINT)                   */
/* ------------------------------------------------------------------ */

/*
 * rtld_trace — emit a string to the kernel console via dbgprint().
 * Compiled out unless RTLD_VERBOSE is defined (see rtld_compat.h).
 */
#ifdef RTLD_VERBOSE
extern void dbgprint(const char *, size_t);
void rtld_trace(const char *msg)
{
    size_t len = 0;
    while (msg[len] != '\0')
        len++;
    dbgprint(msg, len);
}
#endif

/* ------------------------------------------------------------------ */
/* errno support                                                      */
/* ------------------------------------------------------------------ */

/*
 * FreeBSD's rtld_libc.c provides __error() to give rtld its own
 * private errno storage, avoiding any dependency on libthr.
 * QRV-OS threads get errno via TLS (__tls()->__errval), but for
 * the initial rtld port we use a simple static variable.
 */
static int rtld_errno;

int *__error(void)
{
    return &rtld_errno;
}

/*
 * __get_errno_ptr: QRV-OS libc's errno accessor.  Libc objects compiled
 * into rtld (lc_*.o) reference this instead of __error().  Provide a
 * local definition so these references resolve within the rtld binary,
 * avoiding a JUMP_SLOT that would crash during self-relocation.
 */
int *__get_errno_ptr(void)
{
    return &rtld_errno;
}

/*
 * __tls: QRV-OS TLS accessor.  During rtld bootstrap, no real TLS is
 * available.  Provide a static dummy so libc objects (posix_id.c,
 * syscalls.c) compiled into rtld don't generate a JUMP_SLOT.
 * Only pid/tid fields are meaningful at this stage.
 */
static struct _thread_local_storage rtld_tls;

struct _thread_local_storage *__tls(void)
{
    return &rtld_tls;
}

/*
 * ELF TLS TCB pointer for rtld.
 *
 * FreeBSD's rtld uses _tcb_set()/_tcb_get() which on RISC-V would normally
 * write to the tp (thread pointer) register.  QRV-OS uses tp for the QNX
 * TLS structure (_thread_local_storage), set up by the kernel.  We must NOT
 * let rtld overwrite it.
 *
 * Instead, machine/tls.h's _tcb_set()/_tcb_get() store the ELF TCB pointer
 * here.  rtld's own __tls_get_addr() uses this pointer correctly, and the
 * kernel's tp value is preserved for the user process.
 */
struct tcb *_rtld_tcb_ptr;

/* ------------------------------------------------------------------ */
/* String / error formatting                                          */
/* ------------------------------------------------------------------ */

/* rtld_strerror provided by rtld.c */

int strerror_r(int errnum, char *buf, size_t buflen)
{
    extern const char *rtld_strerror(int);
    const char *s = rtld_strerror(errnum);
    size_t len;

    if (buf == NULL || buflen == 0) {
        errno = ERANGE;
        return -1;
    }
    len = 0;
    while (len + 1 < buflen && s[len] != '\0') {
        buf[len] = s[len];
        len++;
    }
    buf[len] = '\0';
    return 0;
}

/* getenv, __progname, __getosreldate provided by rtld.c */

/* ------------------------------------------------------------------ */
/* sysctl                                                             */
/* ------------------------------------------------------------------ */

/*
 * __sysctl / sysctl: FreeBSD rtld uses this to query KERN_OSRELDATE
 * and a few other knobs.  QRV-OS does not have sysctl.
 */
int
__sysctl(const int *name, unsigned int namelen, void *oldp,
         size_t *oldlenp, const void *newp, size_t newlen)
{
    (void) name;
    (void) namelen;
    (void) oldp;
    (void) oldlenp;
    (void) newp;
    (void) newlen;
    errno = ENOSYS;
    return -1;
}

/* ------------------------------------------------------------------ */
/* utrace                                                             */
/* ------------------------------------------------------------------ */

/*
 * utrace: used by FreeBSD rtld for DTrace / ktrace integration.
 * Not applicable to QRV-OS.
 */
int utrace(const void *addr, size_t len)
{
    (void) addr;
    (void) len;
    return 0;                   /* silently succeed */
}

/* ------------------------------------------------------------------ */
/* sigfastblock                                                       */
/* ------------------------------------------------------------------ */

/*
 * __sys_sigfastblock: FreeBSD optimization for deferring signal
 * delivery without a syscall.  QRV-OS does not have this mechanism.
 */
int __sys_sigfastblock(int cmd, void *ptr)
{
    (void) cmd;
    (void) ptr;
    return 0;                   /* no-op */
}

/* ------------------------------------------------------------------ */
/* Thread identity (FreeBSD thr_self / thr_kill fallbacks)            */
/* ------------------------------------------------------------------ */

/*
 * These are fallback stubs in case the qrv_syscalls.c versions are
 * not linked.  Normally rtld_libc.h remaps thr_self / thr_kill to
 * qrv_rtld_thr_self / qrv_rtld_thr_kill, so these should not be
 * reached.  Provided for completeness.
 */
int thr_self(long *idp)
{
    if (idp != NULL)
        *idp = 1;               /* main thread */
    return 0;
}

int thr_kill(long tid, int sig)
{
    (void) tid;
    (void) sig;
    return 0;                   /* NYI */
}

/* ------------------------------------------------------------------ */
/* _getprogname                                                       */
/* ------------------------------------------------------------------ */

const char *_getprogname(void)
{
    extern char *__progname;
    return __progname;
}

/* ------------------------------------------------------------------ */
/* abort (used by assert in debug builds)                             */
/* ------------------------------------------------------------------ */

void abort(void)
{
    /* NYI: raise SIGABRT via SignalKill, then trap */
    __builtin_trap();
}

/* ------------------------------------------------------------------ */
/* __stackavail (TLS not available during rtld bootstrap)             */
/* ------------------------------------------------------------------ */

/*
 * __stackavail: used by alloca() to check remaining stack space.
 * The real implementation reads TLS (__stackaddr), but TLS is not
 * set up during rtld bootstrap. Return a generous estimate.
 */
size_t __stackavail(void)
{
    return 65536;
}

/* ------------------------------------------------------------------ */
/* getpagesize                                                        */
/* ------------------------------------------------------------------ */

/*
 * FreeBSD's rtld_libc.c overrides getpagesize() to read from
 * rtld's page_size variable.  We provide a simple 4K default;
 * will be updated once syspage is consulted.
 */
int getpagesize(void)
{
    return 4096;                /* RISC-V Sv39 page size */
}


/* ------------------------------------------------------------------ */
/* isatty / procmgr_session                                           */
/* ------------------------------------------------------------------ */

/*
 * Dragged in by _connect_ctrl.o (TTY session setup after open()).
 * The rtld never opens terminals, so these are dead code — but the
 * linker pulls them in because _connect_ctrl.c references them.
 */
int isatty(int fd)
{
    (void) fd;
    return 0;                   /* not a TTY */
}

int procmgr_session(int nd, pid_t pid, int fd, unsigned event)
{
    (void) nd;
    (void) pid;
    (void) fd;
    (void) event;
    errno = ENOSYS;
    return -1;
}

/* ------------------------------------------------------------------ */
/* stat64 / fstat64                                                   */
/* ------------------------------------------------------------------ */

/*
 * rtld.c uses plain POSIX names (fstat, stat) which the compiler maps
 * to fstat64/stat64 on LP64.  The rtld_libc.h remaps only cover
 * __sys_* prefixed names, so these fall through to PLT imports.
 *
 * Forward to the real IPC implementations in qrv_syscalls.c.
 * On LP64, struct stat and struct stat64 have identical layout.
 */
extern int qrv_rtld_fstat(int fd, struct stat *sb);
extern int qrv_rtld_open(const char *path, int flags, ...);
extern int qrv_rtld_close(int fd);

int fstat64(int fd, struct stat64 *sb)
{
    return qrv_rtld_fstat(fd, (struct stat *) sb);
}

int stat64(const char *path, struct stat64 *sb)
{
    int fd = qrv_rtld_open(path, O_RDONLY | O_CLOEXEC);
    if (fd == -1)
        return -1;
    int ret = qrv_rtld_fstat(fd, (struct stat *) sb);
    qrv_rtld_close(fd);
    return ret;
}

/*
 * open64 / close — compiler rewrites open() to open64() on LP64.
 * Forward to the IPC-based implementations in qrv_syscalls.c.
 */
int open64(const char *path, int flags, ...)
{
    return qrv_rtld_open(path, flags);
}

int close(int fd)
{
    return qrv_rtld_close(fd);
}

char *realpath(const char *restrict path, char *restrict resolved)
{
    rtld_trace("rtld_stub: realpath\n");
    /* Identity stub: copy path unchanged */
    if (path == NULL) {
        errno = EINVAL;
        return NULL;
    }
    size_t len = 0;
    while (path[len] != '\0')
        len++;
    if (len >= 1024) {          /* PATH_MAX */
        errno = ENAMETOOLONG;
        return NULL;
    }
    memcpy(resolved, path, len + 1);
    return resolved;
}

char *getcwd(char *buf, size_t size)
{
    rtld_trace("rtld_stub: getcwd\n");
    if (buf == NULL || size < 2) {
        errno = ERANGE;
        return NULL;
    }
    buf[0] = '/';
    buf[1] = '\0';
    return buf;
}
