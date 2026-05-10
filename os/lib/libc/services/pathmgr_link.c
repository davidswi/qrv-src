/*
 * pathmgr_link — register a pathname with the path manager.
 *
 * The default (IPC) implementation sends a _connect message to proc.
 * Taskman overrides this by setting _pathmgr_link_hook to its own
 * function that manipulates the pathname tables directly.
 *
 * Original: (c) 2007 QNX Software Systems. Licensed under QNX QCL 2.0.
 * Adapted for QRV-OS.
 */

#include <stdarg.h>
#include <stddef.h>
#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <share.h>
#include <sys/qrv_core.h>
#include <sys/ftype.h>
#include <sys/pathmgr.h>
#include <sys/pathmsg.h>
#include <sys/resmgr.h>

/*
 * Hook for taskman to override pathmgr_link with its own implementation.
 * When NULL, the default IPC-based version is used.
 */
int (*_pathmgr_link_hook)(const char *path, uint32_t nd, pid_t pid,
    int chid, unsigned handle, enum _file_type file_type,
    unsigned flags);

static int pathmgr_link_ipc(const char *path, uint32_t nd, pid_t pid,
    int chid, unsigned handle, enum _file_type file_type, unsigned flags)
{
    struct _io_resmgr_link_extra linkl;
    int fd;

    if (flags & _RESMGR_FLAG_FTYPEALL) {
        file_type = _FTYPE_ALL;
    } else if (file_type < _FTYPE_ANY) {
        errno = EINVAL;
        return -1;
    }

    if (!path || !*path) {
        path = "/";
        flags |= _RESMGR_FLAG_FTYPEONLY;
    } else if (flags & _RESMGR_FLAG_FTYPEONLY) {
        errno = EINVAL;
        return -1;
    }

    linkl.nd = nd;
    linkl.pid = pid ? pid : getpid();
    linkl.chid = chid;
    linkl.handle = handle;
    linkl.file_type = file_type;
    linkl.flags = flags;

    if ((fd = _connect(PATHMGR_COID, path, 0, O_NOCTTY, SH_DENYNO,
            _IO_CONNECT_LINK, 0, 0, _FTYPE_LINK,
            _IO_CONNECT_EXTRA_RESMGR_LINK, sizeof linkl, &linkl,
            0, 0, 0)) == -1) {
        return -1;
    }

    if (flags & PATHMGR_FLAG_STICKY) {
        ConnectDetach(fd);
        fd = 0;
    }
    return fd;
}

int pathmgr_link(const char *path, uint32_t nd, pid_t pid, int chid,
    unsigned handle, enum _file_type file_type, unsigned flags)
{
    if (_pathmgr_link_hook)
        return _pathmgr_link_hook(path, nd, pid, chid, handle,
            file_type, flags);
    return pathmgr_link_ipc(path, nd, pid, chid, handle,
        file_type, flags);
}
