/* Copyright 2007, QNX Software Systems. Licensed under QNX QCL 2.0. Adapted for QRV-OS. */

#include <stdlib.h>
#include <unistd.h>
#include <malloc.h>
#include <errno.h>
#include <devctl.h>
#include <sys/qrv_core.h>
#include <sys/iomsg.h>

int devctl(int fd, unsigned dcmd, void *data_ptr, size_t nbytes, int *info_ptr)
{
    io_devctl_t msg;
    iov_t iov[4];
    int status;

    /* Stuff the message. */
    msg.i.type = _IO_DEVCTL;
    msg.i.combine_len = sizeof msg.i;
    msg.i.dcmd = dcmd;
    msg.i.nbytes = (_Int32t) nbytes;
    msg.i.zero = 0;

    /* Setup data to the device. */
    SETIOV(iov + 0, &msg.i, sizeof msg.i);
    SETIOV(iov + 1, data_ptr, ((unsigned) dcmd & DEVDIR_TO) ? nbytes : 0);

    /* Setup data from the device. */
    SETIOV(iov + 2, &msg.o, sizeof msg.o);
    SETIOV(iov + 3, data_ptr, ((unsigned) dcmd & DEVDIR_FROM) ? nbytes : 0);

    if ((status = MsgSendv_r(fd, iov + 0,
                             GETIOVLEN(&iov[1]) ? 2 : 1,
                             iov + 2, GETIOVLEN(&iov[3]) ? 2 : 1)) != EOK) {
        return status == -ENOSYS ? ENOTTY : -status;
    }

    if (info_ptr) {
        *info_ptr = msg.o.ret_val;
    }

    return EOK;
}
