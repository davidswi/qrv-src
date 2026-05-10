/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdio.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <string.h>
#include <share.h>
#include <sys/iomsg.h>
#include <sys/netmgr.h>

int _sopenfd(int fd, int oflag, int sflag, int xtype)
{
    int fd2;
    io_openfd_t msg;
    struct _server_info info;

    if (fd == -1 || ConnectServerInfo(0, fd, &info) != fd) {
        errno = EBADF;
        return -1;
    }

    if ((fd2 = ConnectAttach(info.nd, info.pid, info.chid, 0, QRV_FLG_COF_CLOEXEC)) == -1) {
        return -1;
    }

    memset(&msg.i, 0x00, sizeof msg.i);
    msg.i.type = _IO_OPENFD;
    msg.i.combine_len = sizeof msg.i;
    msg.i.ioflag = (_Uint32t) ((oflag & ~(O_ACCMODE | O_CLOEXEC)) | ((oflag + 1) & O_ACCMODE));
    msg.i.sflag = (_Uint16t) sflag;
    msg.i.xtype = (_Uint16t) xtype;
    msg.i.info.nd = netmgr_remote_nd(info.nd, ND_LOCAL_NODE);
    msg.i.info.pid = getpid();
    msg.i.info.chid = info.chid;
    msg.i.info.scoid = info.scoid;
    msg.i.info.coid = fd;

    if (MsgSend(fd2, &msg.i, sizeof msg.i, 0, 0) == -1) {
        ConnectDetach(fd2);
        return -1;
    }

    if (!(oflag & O_CLOEXEC))
        ConnectFlags_r(0, fd2, FD_CLOEXEC, 0);

    return fd2;
}

int sopenfd(int fd, int oflag, int sflag)
{
    return _sopenfd(fd, oflag, sflag, _IO_OPENFD_NONE);
}

int openfd(int fd, int oflag)
{
    return sopenfd(fd, oflag, SH_DENYNO);
}
