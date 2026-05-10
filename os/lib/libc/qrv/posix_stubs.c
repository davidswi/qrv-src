/*
 * QRV libc — short-term POSIX function stubs.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * The functions here are placeholder implementations sufficient to
 * make programs that *reference* them link cleanly.  Each one needs
 * a real implementation that talks to taskman / procmgr / the kernel
 * sooner or later.  Marked TODO at every site so they're easy to find
 * and graduate.
 *
 * Surfaced by the mksh port — see doc/md/mksh_port_plan.md.
 */

#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <sys/poll.h>
#include <sys/stat.h>
#include <sys/times.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/*
 * getppid — parent process id.  TODO: ask procmgr.  For now we
 * return 1 (taskman, which is the ancestor of every process).
 */
pid_t
getppid(void)
{
    return 1;
}

/*
 * umask — set/get the file-creation mask.  TODO: needs procmgr
 * integration — every spawn() needs to read it.  For now keep it
 * in-process (per-process state, no propagation).
 */
static mode_t qrv_umask = 022;

mode_t
umask(mode_t cmask)
{
    mode_t old = qrv_umask;
    qrv_umask = cmask & 0777;
    return old;
}

/*
 * ioctl — generic terminal/device control.  TODO: graduate to a
 * real shim over devctl().  For now report "not implemented" so
 * callers can fall back.
 */
int
ioctl(int fd, unsigned long request, ...)
{
    (void)fd;
    (void)request;
    errno = ENOSYS;
    return -1;
}

/*
 * tcflush — discard pending terminal input/output.  TODO: implement
 * via a TCFLSH devctl when the terminal driver grows one.
 */
int
tcflush(int fd, int qsel)
{
    (void)fd;
    (void)qsel;
    return 0;
}

/*
 * alarm — schedule a SIGALRM.  TODO: needs the libc two-thread
 * pulse timer.  For now: no-op (returns 0 = no previous alarm).
 */
unsigned int
alarm(unsigned int seconds)
{
    (void)seconds;
    return 0;
}

/*
 * pause — wait for a signal.  TODO: real implementation pends on
 * the signal-pulse listener.  For now: just sleep forever and let
 * the kernel deliver something.
 */
int
pause(void)
{
    /* sleep in 1-hour chunks until a signal interrupts */
    for (;;) {
        struct timespec ts = { 3600, 0 };
        if (nanosleep(&ts, NULL) < 0 && errno == EINTR)
            return -1;
    }
}

/*
 * times — process accumulated CPU times.  TODO: query taskman.
 * For now report 0 ticks for everything.
 */
clock_t
times(struct tms *buf)
{
    if (buf) {
        buf->tms_utime = buf->tms_stime = 0;
        buf->tms_cutime = buf->tms_cstime = 0;
    }
    return 0;
}

/*
 * poll — I/O multiplexing.  QRV does NOT implement select() —
 * this is the project rule (see project memory).  poll() is the
 * supported API, modelled after the openqnx implementation in
 * lib/c/xopen/poll.c (uses _IO_NOTIFY messages + a SIGSELECT
 * always-blocked signal).
 *
 * TODO: port the openqnx implementation.  For now this is a
 * coarse stub that lets callers compile and links cleanly:
 *
 *   - timeout < 0  -> block forever (we sleep in 1-hour chunks)
 *   - timeout == 0 -> immediate return reporting "nothing ready"
 *   - timeout > 0  -> nanosleep for the timeout, then return 0
 *
 * Callers that depend on poll for actual readiness detection
 * (e.g. mksh's `read -t SECONDS` in non-trivial cases) will see
 * timeouts where they shouldn't, but won't crash.
 */
int
poll(struct pollfd *fds, nfds_t nfds, int timeout_ms)
{
    nfds_t i;

    /* clear revents — we report "nothing ready" */
    for (i = 0; i < nfds; i++)
        fds[i].revents = 0;

    if (timeout_ms == 0)
        return 0;

    if (timeout_ms < 0) {
        for (;;) {
            struct timespec ts = { 3600, 0 };
            (void)nanosleep(&ts, NULL);
        }
    }

    {
        struct timespec ts;
        ts.tv_sec  = timeout_ms / 1000;
        ts.tv_nsec = (long)(timeout_ms % 1000) * 1000000L;
        (void)nanosleep(&ts, NULL);
    }
    return 0;
}
