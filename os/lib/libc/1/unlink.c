/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <share.h>
#include <sys/iomsg.h>

int unlink(const char *path)
{
    int fd;
    int status;

    fd = _connect(QRV_SIDE_CHANNEL, path, S_IFLNK, O_NOCTTY,
                  SH_DENYNO, _IO_CONNECT_UNLINK, 0, 0, 0, 0,
                  0, 0, 0, 0, &status);
    if (fd == -1)
        return -1;
    ConnectDetach(fd);
    return status;
}
