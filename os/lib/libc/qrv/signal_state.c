/*
 * QRV libc — process-wide signal table and dispatcher.
 *
 * Implements the user-space half of the two-thread signal model
 * proposed in doc/md/libc_signals_two_thread.md.  All state lives
 * in this translation unit; the only outside hooks are the
 * functions declared in <signal_state.h>.
 *
 * Concurrency model
 * -----------------
 * One libc-private mutex (`signal_lock`) protects the entire table.
 * Two parties contend for it:
 *   - the system thread, calling __libc_signal_pulse_recv() when a
 *     pulse arrives on the per-process system channel;
 *   - any application thread, calling sigaction / sigprocmask /
 *     raise / kill.
 * Handlers are *always* invoked with the lock released, so they
 * can re-enter the public sig* API without deadlocking.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "signal_state.h"

#include <pthread.h>
#include <signal.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>

#define LIBC_NSIG MAXSIG     /* table size — covers all of [1, MAXSIG] */

/*
 * sigset_t access helpers.  QRV's sigset_t is { uint32_t bits[2]; },
 * 1-indexed (signo 1 lives in bit 0 of bits[0]).
 */
#define SIGSET_BITS  ((unsigned)sizeof(((sigset_t *)0)->bits[0]) * 8)

static inline int
sigset_test(const sigset_t *s, int signo)
{
    unsigned i = (unsigned)(signo - 1);
    return (s->bits[i / SIGSET_BITS] >> (i % SIGSET_BITS)) & 1U;
}

static inline void
sigset_set(sigset_t *s, int signo)
{
    unsigned i = (unsigned)(signo - 1);
    s->bits[i / SIGSET_BITS] |= 1U << (i % SIGSET_BITS);
}

static inline void
sigset_clr(sigset_t *s, int signo)
{
    unsigned i = (unsigned)(signo - 1);
    s->bits[i / SIGSET_BITS] &= ~(1U << (i % SIGSET_BITS));
}

static inline int
sigset_empty(const sigset_t *s)
{
    return s->bits[0] == 0 && s->bits[1] == 0;
}

/*
 * The table.  Static-initialised so that any sigaction() call
 * before pthread_mutex_init runs (impossible in practice — but
 * principled) finds a usable mutex.
 */
static struct {
    struct sigaction handlers[LIBC_NSIG + 1]; /* index 1..LIBC_NSIG */
    sigset_t mask;
    sigset_t pending;
    pthread_mutex_t lock;
} state = {
    .lock = PTHREAD_MUTEX_INITIALIZER,
};

/*
 * Default-action policy.  POSIX defines five categories; we
 * collapse them into terminate / ignore for now (no job-control
 * stop/cont, no core dumps).  SIGKILL and SIGSTOP are uncatchable
 * by definition and never reach this table.
 */
static int
default_is_ignore(int signo)
{
    switch (signo) {
    case SIGCHLD:
    case SIGURG:
    case SIGWINCH:
    case SIGCONT:
    case SIGPWR:
    case SIGTSTP:           /* stop — we don't have job control     */
    case SIGTTIN:           /* stop                                 */
    case SIGTTOU:           /* stop                                 */
        return 1;
    default:
        return 0;
    }
}

static int
signo_uncatchable(int signo)
{
    /* SIGKILL and SIGSTOP cannot be caught, blocked, or ignored. */
    return signo == SIGKILL || signo == SIGSTOP;
}

void
__libc_signal_init(void)
{
    int i;

    /* sigaction[0] is unused (no signal 0).  All others SIG_DFL. */
    for (i = 0; i <= LIBC_NSIG; i++) {
        state.handlers[i].sa_handler = SIG_DFL;
        state.handlers[i].sa_flags = 0;
        sigemptyset(&state.handlers[i].sa_mask);
    }
    sigemptyset(&state.mask);
    sigemptyset(&state.pending);
}

/*
 * deliver_one — run the handler for `signo` if installed and not
 * blocked.  Caller MUST hold state.lock; this function drops the
 * lock around the actual handler call and re-acquires before
 * returning.
 *
 * Returns 1 if a handler ran (or default action terminated us, in
 * which case we don't return), 0 if the signal was blocked or
 * ignored.
 */
static int
deliver_one(int signo)
{
    struct sigaction sa;
    sigset_t saved_mask;

    if (sigset_test(&state.mask, signo)) {
        /* blocked — leave it pending */
        sigset_set(&state.pending, signo);
        return 0;
    }
    sigset_clr(&state.pending, signo);

    sa = state.handlers[signo];

    if (sa.sa_handler == SIG_IGN)
        return 0;

    if (sa.sa_handler == SIG_DFL) {
        if (default_is_ignore(signo))
            return 0;
        /* Default action = terminate.  Drop the lock first so we
           don't carry it into _exit. */
        pthread_mutex_unlock(&state.lock);
        _exit(128 + signo);
    }

    /*
     * Real handler.  POSIX: while running, the signal itself is
     * blocked (unless SA_NODEFER), and any signals listed in
     * sa_mask are also blocked.  Save the previous mask so we can
     * restore it after the handler returns.
     */
    saved_mask = state.mask;
    {
        sigset_t hmask = sa.sa_mask;
        if (!(sa.sa_flags & SA_NODEFER))
            sigset_set(&hmask, signo);
        /* hmask | mask */
        state.mask.bits[0] |= hmask.bits[0];
        state.mask.bits[1] |= hmask.bits[1];
    }

    /* SA_RESETHAND — reset to SIG_DFL before the handler runs */
    if (sa.sa_flags & SA_RESETHAND) {
        state.handlers[signo].sa_handler = SIG_DFL;
        state.handlers[signo].sa_flags = 0;
        sigemptyset(&state.handlers[signo].sa_mask);
    }

    pthread_mutex_unlock(&state.lock);
    sa.sa_handler(signo);
    pthread_mutex_lock(&state.lock);

    /* Restore mask.  If anything became pending and is now
       unblocked, the caller's drain loop will pick it up. */
    state.mask = saved_mask;
    return 1;
}

/*
 * drain — run any pending signals that aren't blocked.  Caller
 * holds the lock.  Loops because each delivery might unblock
 * additional signals (mask is restored after handler returns).
 */
static void
drain(void)
{
    int progress;
    int signo;

    do {
        progress = 0;
        for (signo = 1; signo <= LIBC_NSIG; signo++) {
            if (!sigset_test(&state.pending, signo))
                continue;
            if (sigset_test(&state.mask, signo))
                continue;
            if (deliver_one(signo))
                progress = 1;
            else
                /* blocked or ignored — make sure it doesn't loop */
                sigset_clr(&state.pending, signo);
        }
    } while (progress);
}

/*
 * Pulse from the system thread.  Marks the signal pending and
 * either delivers immediately (unblocked) or leaves it for a
 * future sigprocmask() unblock.
 *
 * Note: handlers invoked from here run on the system thread.
 * Application code that wants in-thread delivery should use
 * raise() (synchronous) or wrap the work in a sigprocmask
 * unblock from the main thread.
 */
void
__libc_signal_pulse_recv(int signo, pid_t sender)
{
    (void)sender;       /* TODO Phase 4: pass via siginfo_t */

    if (signo < 1 || signo > LIBC_NSIG)
        return;

    pthread_mutex_lock(&state.lock);
    sigset_set(&state.pending, signo);
    drain();
    pthread_mutex_unlock(&state.lock);
}

/*
 * raise() — synchronous in-thread dispatch.  No pulse needed;
 * we already are the right thread.
 */
int
__libc_signal_raise(int signo)
{
    if (signo < 1 || signo > LIBC_NSIG) {
        errno = EINVAL;
        return -1;
    }

    pthread_mutex_lock(&state.lock);
    sigset_set(&state.pending, signo);
    drain();
    pthread_mutex_unlock(&state.lock);
    return 0;
}

/*
 * sigaction() — real impl.  Reject SIGKILL/SIGSTOP per POSIX.
 */
int
__libc_sigaction(int signo, const struct sigaction *act,
                 struct sigaction *oact)
{
    if (signo < 1 || signo > LIBC_NSIG) {
        errno = EINVAL;
        return -1;
    }
    if (act && signo_uncatchable(signo)) {
        errno = EINVAL;
        return -1;
    }

    pthread_mutex_lock(&state.lock);
    if (oact)
        *oact = state.handlers[signo];
    if (act) {
        state.handlers[signo] = *act;
        /* SIGKILL / SIGSTOP can't even be ignored — but the test
           above already guards them. */
    }
    pthread_mutex_unlock(&state.lock);
    return 0;
}

/*
 * sigprocmask() — real impl.  After mutating, drain any newly
 * unblocked pending signals from the calling thread.
 */
int
__libc_sigprocmask(int how, const sigset_t *set, sigset_t *oset)
{
    pthread_mutex_lock(&state.lock);
    if (oset)
        *oset = state.mask;
    if (set) {
        sigset_t nset = *set;
        /* SIGKILL / SIGSTOP can never be blocked. */
        sigset_clr(&nset, SIGKILL);
        sigset_clr(&nset, SIGSTOP);

        switch (how) {
        case SIG_BLOCK:
            state.mask.bits[0] |= nset.bits[0];
            state.mask.bits[1] |= nset.bits[1];
            break;
        case SIG_UNBLOCK:
            state.mask.bits[0] &= ~nset.bits[0];
            state.mask.bits[1] &= ~nset.bits[1];
            break;
        case SIG_SETMASK:
            state.mask = nset;
            break;
        default:
            pthread_mutex_unlock(&state.lock);
            errno = EINVAL;
            return -1;
        }
    }
    /* drain anything that's now unblocked */
    if (!sigset_empty(&state.pending))
        drain();
    pthread_mutex_unlock(&state.lock);
    return 0;
}
