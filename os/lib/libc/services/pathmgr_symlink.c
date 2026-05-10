/*
 * pathmgr_symlink — create a process-manager symlink.
 *
 * Original: (c) 2007 QNX Software Systems. Licensed under QNX QCL 2.0.
 * Adapted for QRV-OS.
 */

#include <errno.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <share.h>
#include <sys/qrv_core.h>
#include <sys/ftype.h>
#include <sys/pathmgr.h>
#include <sys/pathmsg.h>
#include <sys/stat.h>

int pathmgr_symlink(const char *path, const char *symlinkp)
{
    int fd;

    fd = _connect(PATHMGR_COID, symlinkp,
            S_IFLNK | S_IPERMS, O_CREAT | O_EXCL | O_NOCTTY, SH_DENYNO,
            _IO_CONNECT_LINK, 0, 0, _FTYPE_LINK,
            _IO_CONNECT_EXTRA_PROC_SYMLINK,
            (unsigned)(strlen(path) + 1), path, 0, 0, 0);
    if (fd == -1)
        return -1;
    ConnectDetach(fd);
    return 0;
}
