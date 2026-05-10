/*
 * timers.c — TimerCreate / TimerDestroy conformance tests.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/qrv_core.h>
#include <sys/siginfo.h>

#include "test.h"

/*
 * Helper: build a SIGEV_PULSE event using the process's system channel.
 * The (void *)(uintptr_t) dance avoids a -Wint-to-pointer-cast warning
 * from the SIGEV_PULSE_INIT macro's sival_ptr assignment.
 */
static void make_pulse_event(struct sigevent *ev, int code, uintptr_t value)
{
    SIGEV_PULSE_INIT(ev, SYSMGR_COID, 10, code, (void *)value);
}

/*
 * Wrapper: TimerCreate returns int, TimerDestroy takes timer_t.
 * This avoids -Wsign-conversion on every call site.
 */
static int destroy_timer(int tid)
{
    return TimerDestroy((timer_t)tid);
}

static int destroy_timer_r(int tid)
{
    return TimerDestroy_r((timer_t)tid);
}

/* ----------------------------------------------------------------
 * TimerCreate — success cases
 * ---------------------------------------------------------------- */

static void test_timer_create_realtime(void)
{
    struct sigevent ev;
    int tid;

    make_pulse_event(&ev, 42, 0);
    errno = 0;
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    check(tid >= 0,
          "TimerCreate(CLOCK_REALTIME, pulse)",
          "expected valid timer ID");

    if (tid >= 0) {
        /* Verify we can destroy it */
        int rc = destroy_timer(tid);
        check(rc == 0,
              "TimerDestroy after CLOCK_REALTIME create",
              "expected 0");
    }
}

static void test_timer_create_monotonic(void)
{
    struct sigevent ev;
    int tid;

    make_pulse_event(&ev, 43, 0);
    errno = 0;
    tid = TimerCreate(CLOCK_MONOTONIC, &ev);
    check(tid >= 0,
          "TimerCreate(CLOCK_MONOTONIC, pulse)",
          "expected valid timer ID");

    if (tid >= 0)
        destroy_timer(tid);
}

static void test_timer_create_softtime(void)
{
    struct sigevent ev;
    int tid;

    make_pulse_event(&ev, 44, 0);
    errno = 0;
    tid = TimerCreate(CLOCK_SOFTTIME, &ev);
    check(tid >= 0,
          "TimerCreate(CLOCK_SOFTTIME, pulse)",
          "expected valid timer ID (equiv to CLOCK_REALTIME)");

    if (tid >= 0)
        destroy_timer(tid);
}

static void test_timer_create_unique_ids(void)
{
    struct sigevent ev;
    int t1, t2, t3;

    make_pulse_event(&ev, 45, 0);
    t1 = TimerCreate(CLOCK_REALTIME, &ev);
    t2 = TimerCreate(CLOCK_REALTIME, &ev);
    t3 = TimerCreate(CLOCK_REALTIME, &ev);

    check(t1 >= 0 && t2 >= 0 && t3 >= 0,
          "TimerCreate x3 all succeed",
          "expected three valid timer IDs");

    check(t1 != t2 && t2 != t3 && t1 != t3,
          "TimerCreate returns unique IDs",
          "timer IDs must be distinct");

    if (t1 >= 0) destroy_timer(t1);
    if (t2 >= 0) destroy_timer(t2);
    if (t3 >= 0) destroy_timer(t3);
}

/* ----------------------------------------------------------------
 * TimerCreate — error cases
 * ---------------------------------------------------------------- */

static void test_timer_create_invalid_clock(void)
{
    struct sigevent ev;
    int tid;
    char detail[128];

    make_pulse_event(&ev, 50, 0);
    errno = 0;
    tid = TimerCreate(999, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=%d (%s)",
             tid, errno, strerror(errno));
    check(tid == -1 && errno == EINVAL,
          "TimerCreate(999) -> EINVAL",
          detail);
}

static void test_timer_create_negative_clock(void)
{
    struct sigevent ev;
    int tid;
    char detail[128];

    make_pulse_event(&ev, 51, 0);
    errno = 0;
    tid = TimerCreate((clockid_t)-1, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=%d (%s)",
             tid, errno, strerror(errno));
    check(tid == -1 && errno == EINVAL,
          "TimerCreate(-1) -> EINVAL",
          detail);
}

static void test_timer_create_null_event(void)
{
    int tid;
    char detail[128];

    errno = 0;
    tid = TimerCreate(CLOCK_REALTIME, NULL);
    snprintf(detail, sizeof detail, "tid=%d errno=%d (%s)",
             tid, errno, strerror(errno));
    check(tid == -1 && errno == EINVAL,
          "TimerCreate(NULL event) -> EINVAL",
          detail);
}

static void test_timer_create_signal_event_rejected(void)
{
    struct sigevent ev;
    int tid;
    char detail[128];

    /* SIGEV_SIGNAL — rejected because signals are removed */
    memset(&ev, 0, sizeof ev);
    ev.sigev_notify = SIGEV_SIGNAL;
    ev.sigev_signo = 14; /* SIGALRM */
    errno = 0;
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=%d (%s)",
             tid, errno, strerror(errno));
    check(tid == -1 && errno == EINVAL,
          "TimerCreate(SIGEV_SIGNAL) -> EINVAL",
          detail);

    /* SIGEV_SIGNAL_THREAD — also rejected */
    memset(&ev, 0, sizeof ev);
    ev.sigev_notify = SIGEV_SIGNAL_THREAD;
    ev.sigev_signo = 14;
    errno = 0;
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=%d (%s)",
             tid, errno, strerror(errno));
    check(tid == -1 && errno == EINVAL,
          "TimerCreate(SIGEV_SIGNAL_THREAD) -> EINVAL",
          detail);
}

static void test_timer_create_pulse_bad_coid(void)
{
    struct sigevent ev;
    int tid;
    char detail[128];

    /* SIGEV_PULSE with an invalid connection ID */
    SIGEV_PULSE_INIT(&ev, 0x7FFFFFFF, 10, 99, 0);
    errno = 0;
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=%d (%s)",
             tid, errno, strerror(errno));
    check(tid == -1 && errno == EBADF,
          "TimerCreate(pulse, bad coid) -> EBADF",
          detail);
}

/* ----------------------------------------------------------------
 * TimerCreate_r — raw return variant
 * ---------------------------------------------------------------- */

static void test_timer_create_r_success(void)
{
    struct sigevent ev;
    int tid;
    char detail[128];

    make_pulse_event(&ev, 60, 0);
    errno = 0xDEAD; /* should NOT be touched */
    tid = TimerCreate_r(CLOCK_REALTIME, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=0x%x", tid, errno);
    check(tid >= 0,
          "TimerCreate_r(CLOCK_REALTIME) succeeds",
          detail);

    if (tid >= 0)
        destroy_timer(tid);
}

static void test_timer_create_r_invalid_clock(void)
{
    struct sigevent ev;
    int tid;
    char detail[128];

    make_pulse_event(&ev, 61, 0);
    errno = 0xDEAD;
    tid = TimerCreate_r(999, &ev);
    snprintf(detail, sizeof detail, "tid=%d errno=0x%x", tid, errno);
    check(tid == -EINVAL,
          "TimerCreate_r(999) returns -EINVAL",
          detail);
    check(errno == 0xDEAD,
          "TimerCreate_r does not modify errno",
          detail);
}

/* ----------------------------------------------------------------
 * TimerDestroy — success cases
 * ---------------------------------------------------------------- */

static void test_timer_destroy_valid(void)
{
    struct sigevent ev;
    int tid, rc;
    char detail[64];

    make_pulse_event(&ev, 70, 0);
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    if (tid < 0) {
        test_fail("TimerDestroy(valid) — setup failed", strerror(errno));
        return;
    }

    errno = 0;
    rc = destroy_timer(tid);
    snprintf(detail, sizeof detail, "rc=%d errno=%d", rc, errno);
    check(rc == 0,
          "TimerDestroy(valid timer)",
          detail);
}

/* ----------------------------------------------------------------
 * TimerDestroy — error cases
 * ---------------------------------------------------------------- */

static void test_timer_destroy_invalid_id(void)
{
    int rc;
    char detail[64];

    errno = 0;
    rc = TimerDestroy((timer_t)99999);
    snprintf(detail, sizeof detail, "rc=%d errno=%d (%s)",
             rc, errno, strerror(errno));
    check(rc == -1 && errno == EINVAL,
          "TimerDestroy(99999) -> EINVAL",
          detail);
}

static void test_timer_destroy_negative_id(void)
{
    int rc;
    char detail[64];

    errno = 0;
    rc = TimerDestroy((timer_t)-1);
    snprintf(detail, sizeof detail, "rc=%d errno=%d (%s)",
             rc, errno, strerror(errno));
    check(rc == -1 && errno == EINVAL,
          "TimerDestroy(-1) -> EINVAL",
          detail);
}

static void test_timer_destroy_double(void)
{
    struct sigevent ev;
    int tid, rc;
    char detail[64];

    make_pulse_event(&ev, 71, 0);
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    if (tid < 0) {
        test_fail("TimerDestroy(double) — setup failed", strerror(errno));
        return;
    }

    destroy_timer(tid);

    /* Second destroy should fail */
    errno = 0;
    rc = destroy_timer(tid);
    snprintf(detail, sizeof detail, "rc=%d errno=%d (%s)",
             rc, errno, strerror(errno));
    check(rc == -1 && errno == EINVAL,
          "TimerDestroy(already destroyed) -> EINVAL",
          detail);
}

/* ----------------------------------------------------------------
 * TimerDestroy_r — raw return variant
 * ---------------------------------------------------------------- */

static void test_timer_destroy_r_valid(void)
{
    struct sigevent ev;
    int tid, rc;
    char detail[64];

    make_pulse_event(&ev, 80, 0);
    tid = TimerCreate(CLOCK_REALTIME, &ev);
    if (tid < 0) {
        test_fail("TimerDestroy_r(valid) — setup failed", strerror(errno));
        return;
    }

    errno = 0xDEAD;
    rc = destroy_timer_r(tid);
    snprintf(detail, sizeof detail, "rc=%d errno=0x%x", rc, errno);
    check(rc == EOK,
          "TimerDestroy_r(valid) returns EOK",
          detail);
}

static void test_timer_destroy_r_invalid(void)
{
    int rc;
    char detail[64];

    errno = 0xDEAD;
    rc = TimerDestroy_r((timer_t)99999);
    snprintf(detail, sizeof detail, "rc=%d errno=0x%x", rc, errno);
    check(rc == -EINVAL,
          "TimerDestroy_r(99999) returns -EINVAL",
          detail);
    check(errno == 0xDEAD,
          "TimerDestroy_r does not modify errno",
          detail);
}

/* ----------------------------------------------------------------
 * Stress: create many timers, exhaust pool
 * ---------------------------------------------------------------- */

static void test_timer_create_exhaust(void)
{
    struct sigevent ev;
    int ids[256];
    int count = 0;
    int got_eagain = 0;
    char detail[128];

    make_pulse_event(&ev, 90, 0);

    /* Create timers until we get EAGAIN or hit our array limit */
    for (count = 0; count < 256; count++) {
        errno = 0;
        ids[count] = TimerCreate(CLOCK_REALTIME, &ev);
        if (ids[count] == -1) {
            if (errno == EAGAIN)
                got_eagain = 1;
            break;
        }
    }

    snprintf(detail, sizeof detail, "created %d timers before EAGAIN", count);
    check(got_eagain || count == 256,
          "TimerCreate exhaustion returns EAGAIN",
          detail);

    check(count > 0,
          "TimerCreate created at least one timer",
          detail);

    /* Clean up all created timers */
    for (int i = 0; i < count; i++)
        destroy_timer(ids[i]);
}

/* ----------------------------------------------------------------
 * ID reuse: after destroy, the ID can be reused
 * ---------------------------------------------------------------- */

static void test_timer_id_reuse(void)
{
    struct sigevent ev;
    int t1, t2;
    char detail[64];

    make_pulse_event(&ev, 91, 0);
    t1 = TimerCreate(CLOCK_REALTIME, &ev);
    if (t1 < 0) {
        test_fail("timer ID reuse — setup failed", strerror(errno));
        return;
    }

    destroy_timer(t1);

    /* Create again — may get the same ID */
    t2 = TimerCreate(CLOCK_REALTIME, &ev);
    snprintf(detail, sizeof detail, "t1=%d t2=%d", t1, t2);
    check(t2 >= 0,
          "TimerCreate after destroy succeeds",
          detail);

    if (t2 >= 0)
        destroy_timer(t2);
}

/* ----------------------------------------------------------------
 * Entry point
 * ---------------------------------------------------------------- */

void test_timers(void)
{
    /* TimerCreate success */
    test_timer_create_realtime();
    test_timer_create_monotonic();
    test_timer_create_softtime();
    test_timer_create_unique_ids();

    /* TimerCreate errors */
    test_timer_create_invalid_clock();
    test_timer_create_negative_clock();
    test_timer_create_null_event();
    test_timer_create_signal_event_rejected();
    test_timer_create_pulse_bad_coid();

    /* TimerCreate_r */
    test_timer_create_r_success();
    test_timer_create_r_invalid_clock();

    /* TimerDestroy success */
    test_timer_destroy_valid();

    /* TimerDestroy errors */
    test_timer_destroy_invalid_id();
    test_timer_destroy_negative_id();
    test_timer_destroy_double();

    /* TimerDestroy_r */
    test_timer_destroy_r_valid();
    test_timer_destroy_r_invalid();

    /* Stress / edge cases */
    test_timer_create_exhaust();
    test_timer_id_reuse();
}
