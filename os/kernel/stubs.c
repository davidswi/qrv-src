/*
 * stubs.c — Stub functions for kernel subsystems not yet compiled in.
 *
 * This file provides minimal implementations for functions that the kernel
 * references but whose real implementations live in modules not yet added
 * to the build (ker_message, ker_signal, ker_sched, nano_xfer, etc.).
 *
 * As each subsystem is compiled in, its stubs should be removed from here.
 *
 * License: Apache 2.0
 */

#include "externs.h"

int __pagefault_handler(int faultcode, void *faultaddr, tThread *thp)
{
    crash_halt("__pagefault_handler: code=%d addr=%p thp=%p", faultcode, faultaddr, thp);
    return -1;
}

struct sigevent *reboot_handler(void)
{
    crash_halt("%s called\n", __func__);
    return NULL;
}

void rdecl panic(const char *file, int line)
{
    crash_halt("PANIC: %s:%d", file, line);
}

void hook_idle(uint64_t *t, struct qtime_entry *qtp, tInterrupt *itp)
{
    (void)t; (void)qtp; (void)itp;
}
