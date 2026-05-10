/*
 * kerext_reboot.c — System reboot via cpu_reboot().
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "externs.h"
#include <cpu_inline.h>

static void reboot(void *abnormal)
{
    (void)abnormal;
    lock_kernel();
    cpu_reboot();
}

void RebootSystem(int abnormal)
{
    if (!am_inkernel())
        __Ring0(reboot, (void *)(uintptr_t)abnormal);
    reboot((void *)(uintptr_t)abnormal);
    cpu_halt();
}

static void do_shutdown(void *arg)
{
    (void)arg;
    lock_kernel();
    cpu_shutdown();
}

void ShutdownSystem(void)
{
    if (!am_inkernel())
        __Ring0(do_shutdown, NULL);
    do_shutdown(NULL);
    cpu_halt();
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(RebootSystem);
EXPORT_SYMBOL(ShutdownSystem);
#endif
