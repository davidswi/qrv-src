/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <sys/iomsg.h>

long fpathconf(int fd, int name)
{
    io_pathconf_t msg;
    int ret;

    msg.i.type = _IO_PATHCONF;
    msg.i.combine_len = sizeof msg.i;
    msg.i.name = (short)name;
    msg.i.zero = 0;
    ret = MsgSendnc(fd, &msg.i, sizeof msg.i, 0, 0);
    if (ret == -1 && name == _PC_2_SYMLINKS && errno == ENOSYS) {
        errno = 0;
        return 0;
    }
    return ret;
}
