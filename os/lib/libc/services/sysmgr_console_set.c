/*
 * sysmgr_console_set() — set the system console device.
 *
 * Sends _SYS_CONSOLE to taskman, which updates the /dev/console
 * symlink to point to the given path.
 *
 * License: Apache 2.0
 */

#include <errno.h>
#include <string.h>
#include <sys/qrv_core.h>
#include <sys/sysmsg.h>
#include <sys/iomsg.h>

int sysmgr_console_set(const char *path)
{
    struct {
        struct _sys_console hdr;
        char path[PATH_MAX];
    } msg;
    unsigned len;

    if (path == NULL)
        return EINVAL;

    len = (unsigned)strlen(path) + 1;
    if (len > PATH_MAX)
        return ENAMETOOLONG;

    msg.hdr.type = _SYS_CONSOLE;
    msg.hdr.pathlen = (_Uint16t)len;
    memcpy(msg.path, path, len);

    return MsgSendnc(SYSMGR_COID, &msg, sizeof(msg.hdr) + len, 0, 0);
}
