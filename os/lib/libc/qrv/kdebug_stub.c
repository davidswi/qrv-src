/*
 * Stub implementations for kernel debugger interface.
 * QRV-OS does not yet have an in-kernel debugger.
 */

#include <errno.h>
#include <sys/kdebug.h>

int kdebug_attach(struct kdebug_entry *entry)
{
    return EOK;
}

int kdebug_detach(struct kdebug_entry *entry)
{
    return EOK;
}

void *kdebug_kdump_private(void)
{
    return (void *) 0;
}

int kdebug_unlink(struct kdebug_entry *entry)
{
    return EOK;
}

int kdebug_watch_entry(struct kdebug_entry *entry, unsigned flags)
{
    return EOK;
}
