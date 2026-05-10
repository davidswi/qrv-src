/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stddef.h>
#include <unistd.h>
#include <sys/iomgr.h>
#include <sys/iomsg.h>
#include <sys/qrv_core.h>

int iofdinfo(int fd, unsigned flags, struct _fdinfo *info, char *path, int maxlen)
{
    io_fdinfo_t msg;
    iov_t iov[3];

    msg.i.type = _IO_FDINFO;
    msg.i.combine_len = sizeof msg.i;
    msg.i.flags = flags;
    msg.i.path_len = path ? maxlen : 0;
    msg.i.reserved = 0;

    SETIOV(iov + 0, &msg.o, offsetof(struct _io_fdinfo_reply, info));
    if (info) {
        SETIOV(iov + 1, info, sizeof msg.o.info);
    } else {
        SETIOV(iov + 1, &msg.o.info, sizeof msg.o.info);
    }
    SETIOV(iov + 2, path, msg.i.path_len);

    return MsgSendsvnc(fd, &msg.i, sizeof msg.i, iov, 3);
}
