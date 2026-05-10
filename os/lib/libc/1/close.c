/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <sys/iomsg.h>

int close(int fd)
{
    io_close_t msg;
    int ret, err;

    msg.i.type = _IO_CLOSE;
    msg.i.combine_len = sizeof msg.i;
    if ((ret = MsgSend(fd, &msg.i, sizeof msg.i, 0, 0)) != -1
        || errno != EINTR) {
        if ((err = ConnectDetach_r(fd)) == EOK)
            return ret;
        if (ret != -1)
            errno = err;
    }
    return -1;
}
