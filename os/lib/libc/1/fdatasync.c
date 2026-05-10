/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <sys/iomsg.h>

int fdatasync(int fd)
{
    io_sync_t msg;

    msg.i.type = _IO_SYNC;
    msg.i.combine_len = sizeof msg.i;
    msg.i.flag = O_DSYNC;
    return MsgSendnc(fd, &msg.i, sizeof msg.i, 0, 0);
}
