/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <fcntl.h>
#include <sys/qrv_core.h>
#include <sys/iomsg.h>

int _connect_combine(const char *path, mode_t mode, unsigned oflag,
                     unsigned sflag, int testcancel, unsigned file_type,
                     unsigned extra_len, void *extra,
                     unsigned response_len, void *response)
{
    int fd, status;

    fd = _connect(QRV_SIDE_CHANNEL, path, mode, oflag, sflag,
                  _IO_CONNECT_COMBINE_CLOSE, testcancel, 0,
                  file_type, 0, extra_len, extra,
                  response_len, response, &status);
    if (fd == -1)
        return -1;
    ConnectDetach(fd);
    return status;
}
