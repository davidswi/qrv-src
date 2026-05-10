/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <share.h>
#include <sys/iomsg.h>
#include <sys/ftype.h>

int
pipe(int fildes[2])
{
    if ((fildes[0] = _connect(0, "/dev/pipe", 0, O_RDONLY | O_NOCTTY,
            SH_DENYNO, _IO_CONNECT_OPEN, 0,
            _IO_FLAG_RD | _IO_FLAG_WR, _FTYPE_PIPE,
            0, 0, 0, 0, 0, 0)) != -1) {
        if ((fildes[1] = _sopenfd(fildes[0], O_WRONLY, SH_DENYNO,
                _IO_OPENFD_PIPE)) != -1) {
            return 0;
        }
        close(fildes[0]);
    } else if (errno == ENOENT) {
        errno = ENOSYS;
    }
    return -1;
}
