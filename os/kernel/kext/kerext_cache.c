/*
 * CacheControl — no-op on RISC-V.
 *
 * QRV-OS has no callouts, and RISC-V has no software-managed cache
 * coherency.  The only cache operation needed is fence.i for icache
 * sync, which is handled by cpu_icache_sync() directly.
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "externs.h"

int CacheControl(void *base, size_t len, int flags)
{
    (void)base;
    (void)len;
    (void)flags;
    return 1; /* full flush — nothing to do */
}

#include "ksymtab.h"
EXPORT_SYMBOL(CacheControl);
