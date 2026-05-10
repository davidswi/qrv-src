/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <sys/iofunc.h>

int _iofunc_isnonblock(int ioflag, int xtype)
{
    if (ioflag & O_NONBLOCK) {
        if (xtype & _IO_XFLAG_BLOCK) {
            ioflag &= ~O_NONBLOCK;
        }
    } else {
        if (xtype & _IO_XFLAG_NONBLOCK) {
            ioflag |= O_NONBLOCK;
        }
    }
    return ioflag & O_NONBLOCK;
}
