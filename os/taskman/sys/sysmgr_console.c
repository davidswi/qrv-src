/*
 * sysmgr_console.c — handle _SYS_CONSOLE message.
 *
 * Updates the /dev/console symlink to point to a new device path.
 * Called when a real console driver (e.g. devc-ser8250) is ready
 * and the system should switch from the boot console (devtext)
 * to the interrupt-driven driver.
 *
 * License: Apache 2.0
 */

#include "externs.h"
#include <sys/pathmgr.h>

int sysmgr_console(resmgr_context_t *ctp, sys_console_t *msg)
{
    char path[PATH_MAX];
    int pathlen;

    pathlen = (int)msg->i.pathlen;
    if (pathlen <= 0 || pathlen > PATH_MAX)
        return EINVAL;

    /*
     * The full message (header + path) was delivered inline by
     * MsgReceive — `msg` points at the dispatcher's receive buffer,
     * which is sized for the largest proc_msg_union member, so the
     * path sits right after the _sys_console header.  Read it from
     * there instead of round-tripping through MsgRead, which has
     * been intermittently returning EFAULT on the fast BUFF_MSG
     * path for small messages.
     */
    if ((unsigned)ctp->info.msglen < sizeof(struct _sys_console) + (unsigned)pathlen)
        return EFAULT;
    memcpy(path, (const char *)msg + sizeof(struct _sys_console),
           (size_t)pathlen);

    path[pathlen - 1] = '\0';

    /* Remove old symlink and create new one */
    unlink("/dev/console");

    if (pathmgr_symlink(path, "/dev/console") == -1) {
        kprintf("sysmgr_console: symlink %s -> /dev/console failed\n", path);
        return errno;
    }

    LOGF_I("system console set to %s\n", path);
    return EOK;
}
