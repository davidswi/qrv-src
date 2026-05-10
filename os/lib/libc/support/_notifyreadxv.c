/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stddef.h>
#include <unistd.h>
#include <errno.h>
#include <malloc.h>
#include <sys/iomsg.h>
#include <sys/uio.h>

ssize_t
_notifyreadxv(int fd, int action, int flags,
    const struct sigevent *event, iov_t *iov, int nparts,
    unsigned xtype, void *xdata, size_t xdatalen, size_t nbytes)
{
    int size;
    void *ptr;
    union {
        struct notify_read {
            struct _io_notify notify;
            struct _io_read read;
        } i;
        union {
            struct _io_notify_reply notify;
        } o;
    } msg;

    msg.i.notify.type = _IO_NOTIFY;
    msg.i.notify.combine_len = sizeof msg.i.notify;
    msg.i.notify.action = action;
    msg.i.notify.flags = (unsigned)flags;
    if (event)
        msg.i.notify.event = *event;

    if (iov) {
        if (nparts < 1 || (int)xdatalen < 0) {
            errno = EINVAL;
            return -1;
        }
        ptr = &msg.i.read;
        size = sizeof msg.i.read;
        if (event || (action & _NOTIFY_ACTION_POLL)) {
            ptr = &msg.i;
            size = offsetof(struct notify_read, read) + sizeof msg.i.read;
            msg.i.notify.combine_len =
                offsetof(struct notify_read, read) | _IO_COMBINE_FLAG;
        }
        msg.i.read.type = _IO_READ;
        msg.i.read.combine_len = sizeof msg.i.read;
        msg.i.read.xtype = (uint16_t)xtype;
        msg.i.read.zero = 0;

        if ((msg.i.read.nbytes = nbytes) == 0) {
            int i;
            for (i = 1; i < nparts; i++)
                msg.i.read.nbytes += GETIOVLEN(&iov[i]);
        }
        SETIOV(iov + 0, xdata, xdatalen);

        return MsgSendv(fd, ptr, -size, iov, nparts);
    }

    if (MsgSend(fd, &msg.i.notify, sizeof msg.i.notify,
                &msg.o.notify, sizeof msg.o.notify) == -1)
        return -1;
    return msg.o.notify.flags;
}

ssize_t
_readx(int fd, void *buff, size_t nbytes, unsigned xtype,
    void *xdata, size_t xdatalen)
{
    iov_t iov[2];

    SETIOV(iov + 1, buff, nbytes);
    return _notifyreadxv(fd, 0, 0, 0, iov, 2, xtype, xdata,
        xdatalen, nbytes);
}

ssize_t
_readxv(int fd, iov_t *iov, int nparts, unsigned xtype,
    void *xdata, size_t xdatalen, size_t nbytes)
{
    return _notifyreadxv(fd, 0, 0, 0, iov, nparts, xtype, xdata,
        xdatalen, nbytes);
}
