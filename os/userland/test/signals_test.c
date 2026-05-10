/*
 * signals_test.c — exercise the libc signal API.
 *
 * Phase-1 + Phase-2 of the two-thread signal model:
 *   - sigaction round-trip
 *   - signal() returns previous handler
 *   - raise() runs the handler synchronously before returning
 *   - sigprocmask(SIG_BLOCK) holds a raised signal until unblock
 *   - kill(getpid(), sig) goes through the system thread
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sched.h>

#include "test.h"

/* Handlers can only safely touch volatile sig_atomic_t under POSIX. */
static volatile sig_atomic_t flag_usr1;
static volatile sig_atomic_t flag_usr2;
static volatile sig_atomic_t handler_signo;

static void
catch_usr1(int sig)
{
    handler_signo = sig;
    flag_usr1 = 1;
}

static void
catch_usr2(int sig)
{
    handler_signo = sig;
    flag_usr2 = 1;
}

/*
 * sigaction round-trip: install a handler, read it back, install a
 * different one, verify the previous one was returned.
 */
static void
test_sigaction_roundtrip(void)
{
    struct sigaction act, oact;

    memset(&act, 0, sizeof(act));
    act.sa_handler = catch_usr1;
    sigemptyset(&act.sa_mask);
    act.sa_flags = 0;

    check(sigaction(SIGUSR1, &act, NULL) == 0,
          "sigaction install SIGUSR1", "non-zero return");

    memset(&oact, 0, sizeof(oact));
    check(sigaction(SIGUSR1, NULL, &oact) == 0,
          "sigaction query SIGUSR1", "non-zero return");
    check(oact.sa_handler == catch_usr1,
          "sigaction round-trip handler matches", "handler differs");

    /* Restore SIG_DFL */
    act.sa_handler = SIG_DFL;
    check(sigaction(SIGUSR1, &act, &oact) == 0,
          "sigaction reset to SIG_DFL", "non-zero return");
    check(oact.sa_handler == catch_usr1,
          "sigaction returns previous handler", "previous handler not returned");
}

/*
 * SIGKILL and SIGSTOP must be rejected by sigaction with EINVAL.
 */
static void
test_sigaction_uncatchable(void)
{
    struct sigaction act;
    int rc;

    memset(&act, 0, sizeof(act));
    act.sa_handler = catch_usr1;

    errno = 0;
    rc = sigaction(SIGKILL, &act, NULL);
    check(rc == -1 && errno == EINVAL,
          "sigaction SIGKILL rejected with EINVAL", "wrong rc/errno");

    errno = 0;
    rc = sigaction(SIGSTOP, &act, NULL);
    check(rc == -1 && errno == EINVAL,
          "sigaction SIGSTOP rejected with EINVAL", "wrong rc/errno");
}

/*
 * raise(): the handler runs synchronously, before raise() returns.
 */
static void
test_raise(void)
{
    struct sigaction act;

    memset(&act, 0, sizeof(act));
    act.sa_handler = catch_usr1;
    sigaction(SIGUSR1, &act, NULL);

    flag_usr1 = 0;
    handler_signo = 0;

    check(raise(SIGUSR1) == 0, "raise(SIGUSR1) returns 0", "non-zero");
    check(flag_usr1 == 1, "raise: handler ran before return", "flag not set");
    check(handler_signo == SIGUSR1, "raise: handler saw correct signo",
          "wrong signo");

    act.sa_handler = SIG_DFL;
    sigaction(SIGUSR1, &act, NULL);
}

/*
 * signal() returns the previous handler.
 */
static void
test_signal_returns_prev(void)
{
    void (*prev)(int);

    /* Install catch_usr2 first */
    prev = signal(SIGUSR2, catch_usr2);
    check(prev != SIG_ERR, "signal() install ok", "SIG_ERR");

    /* Replace with catch_usr1; should return catch_usr2 */
    prev = signal(SIGUSR2, catch_usr1);
    check(prev == catch_usr2, "signal() returns previous handler",
          "wrong prev handler");

    /* Reset to SIG_DFL */
    signal(SIGUSR2, SIG_DFL);
}

/*
 * sigprocmask: block SIGUSR1, raise it, verify handler did NOT run.
 * Then unblock and verify the handler runs as we drain pending.
 */
static void
test_sigprocmask_block(void)
{
    struct sigaction act;
    sigset_t mask, oldmask;

    memset(&act, 0, sizeof(act));
    act.sa_handler = catch_usr1;
    sigaction(SIGUSR1, &act, NULL);

    sigemptyset(&mask);
    sigaddset(&mask, SIGUSR1);

    check(sigprocmask(SIG_BLOCK, &mask, &oldmask) == 0,
          "sigprocmask BLOCK SIGUSR1", "non-zero return");

    flag_usr1 = 0;
    raise(SIGUSR1);
    check(flag_usr1 == 0, "raise blocked: handler did NOT run", "flag set");

    /* Unblock — handler should drain immediately */
    check(sigprocmask(SIG_UNBLOCK, &mask, NULL) == 0,
          "sigprocmask UNBLOCK SIGUSR1", "non-zero return");
    check(flag_usr1 == 1, "unblock: pending handler drained", "flag not set");

    /* Restore original mask */
    sigprocmask(SIG_SETMASK, &oldmask, NULL);
    act.sa_handler = SIG_DFL;
    sigaction(SIGUSR1, &act, NULL);
}

/*
 * kill(getpid(), SIGUSR2): the signal goes via taskman → pulse →
 * system thread → handler.  Different from raise(), which runs in
 * the calling thread.  We poll briefly for the handler to run.
 */
static void
test_kill_self(void)
{
    struct sigaction act;
    int tries;

    memset(&act, 0, sizeof(act));
    act.sa_handler = catch_usr2;
    sigaction(SIGUSR2, &act, NULL);

    flag_usr2 = 0;
    handler_signo = 0;

    check(kill(getpid(), SIGUSR2) == 0, "kill(getpid, SIGUSR2) ok",
          "non-zero return");

    /* The pulse is delivered via the system thread — yield to let it
       run.  Bound the wait so a stuck system thread fails the test
       cleanly instead of hanging. */
    for (tries = 0; tries < 100 && flag_usr2 == 0; tries++)
        sched_yield();

    check(flag_usr2 == 1, "kill: handler ran on system thread",
          "flag not set within 100 yields");
    check(handler_signo == SIGUSR2, "kill: handler saw SIGUSR2",
          "wrong signo");

    act.sa_handler = SIG_DFL;
    sigaction(SIGUSR2, &act, NULL);
}

void
test_signals(void)
{
    test_sigaction_roundtrip();
    test_sigaction_uncatchable();
    test_raise();
    test_signal_returns_prev();
    test_sigprocmask_block();
    test_kill_self();
}
