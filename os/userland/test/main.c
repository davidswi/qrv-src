/*
 * syscall_testing — QRV Kernel Call Conformance Test Suite
 *
 * Exercises kernel calls with both valid and invalid arguments,
 * verifying return values, errno, and side effects.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

/* Test infrastructure */
static int tests_run;
static int tests_passed;
static int tests_failed;

void test_ok(const char *name)
{
    tests_run++;
    tests_passed++;
    printf("  PASS  %s\n", name);
}

void test_fail(const char *name, const char *detail)
{
    tests_run++;
    tests_failed++;
    printf("  FAIL  %s: %s\n", name, detail);
}

void check(int cond, const char *name, const char *detail)
{
    if (cond)
        test_ok(name);
    else
        test_fail(name, detail);
}

/* Subsystem test functions (defined in separate files) */
void test_timers(void);
void test_sync(void);
void test_printf(void);
void test_setjmp(void);
void test_signals(void);

int main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    printf("=== QRV Syscall Conformance Test Suite ===\n\n");

    printf("[timers]\n");
    test_timers();

    printf("\n[sync]\n");
    test_sync();

    printf("\n[printf]\n");
    test_printf();

    printf("\n[setjmp]\n");
    test_setjmp();

    printf("\n[signals]\n");
    test_signals();

    printf("\n=== Results: %d tests, %d passed, %d failed ===\n",
           tests_run, tests_passed, tests_failed);

    return tests_failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
