/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdarg.h>
#include <stddef.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <devctl.h>
#include <devctl/dcmd_all.h>
#include <sys/iomsg.h>
#include <sys/netmgr.h>
#include <sys/qrv_core.h>

int
_vfcntl(int fd, int cmd, va_list ap)
{
    union {
        io_dup_t    dup;
        io_space_t  space;
        io_lock_t   lock;
    } msg;
    iov_t   iov[4];
    int     arg;
    pid_t   pid;

    switch (cmd) {
    case F_DUPFD: {
        struct _server_info info;
        int fd2;
        if (fd == -1 || ((unsigned)fd & QRV_SIDE_CHANNEL) ||
            ConnectServerInfo(0, fd, &info) != fd) {
            errno = EBADF;
            return -1;
        }
        if ((fd2 = va_arg(ap, int)) < 0 || ((unsigned)fd2 & QRV_SIDE_CHANNEL)) {
            errno = EINVAL;
            return -1;
        }
        if ((fd2 = ConnectAttach(info.nd, info.pid, info.chid,
                (unsigned)fd2, QRV_FLG_COF_CLOEXEC)) == -1) {
            return -1;
        }
        msg.dup.i.type = _IO_DUP;
        msg.dup.i.combine_len = sizeof msg.dup;
        msg.dup.i.info.nd = netmgr_remote_nd(info.nd, ND_LOCAL_NODE);
        msg.dup.i.info.pid = getpid();
        msg.dup.i.info.chid = info.chid;
        msg.dup.i.info.scoid = info.scoid;
        msg.dup.i.info.coid = fd;
        if (MsgSendnc(fd2, &msg.dup.i, sizeof msg.dup.i, 0, 0) == -1) {
            ConnectDetach_r(fd2);
            return -1;
        }
        ConnectFlags_r(0, fd2, FD_CLOEXEC, 0);
        return fd2;
    }

    case F_GETFD:
        return ConnectFlags(0, fd, 0, 0);

    case F_SETFD:
        return ConnectFlags(0, fd, ~0U, (unsigned)va_arg(ap, int));

    case F_GETFL:
        if (_devctl(fd, DCMD_ALL_GETFLAGS, &arg, sizeof arg, 0) == -1)
            return -1;
        return arg;

    case F_SETFL:
        arg = va_arg(ap, int);
        return _devctl(fd, DCMD_ALL_SETFLAGS, &arg, sizeof arg,
                       _DEVCTL_FLAG_NORETVAL);

    case F_GETOWN:
        if (_devctl(fd, DCMD_ALL_GETOWN, &pid, sizeof pid, 0) == -1)
            return -1;
        return pid;

    case F_SETOWN:
        pid = va_arg(ap, pid_t);
        return _devctl(fd, DCMD_ALL_SETOWN, &pid, sizeof pid,
                       _DEVCTL_FLAG_NORETVAL);

    case F_ALLOCSP: {
        flock_t *area = va_arg(ap, flock_t *);
        msg.space.i.start = (_Uint64t)area->l_start;
        msg.space.i.len = (_Uint64t)area->l_len;
        msg.space.i.whence = area->l_whence;
        msg.space.i.type = _IO_SPACE;
        msg.space.i.combine_len = sizeof msg.space.i;
        msg.space.i.subtype = (_Uint16t)cmd;
        return MsgSend(fd, &msg.space.i, sizeof msg.space.i, 0, 0);
    }

    case F_FREESP: {
        flock_t *area = va_arg(ap, flock_t *);
        msg.space.i.start = (_Uint64t)area->l_start;
        msg.space.i.len = (_Uint64t)area->l_len;
        msg.space.i.whence = area->l_whence;
        msg.space.i.type = _IO_SPACE;
        msg.space.i.combine_len = sizeof msg.space.i;
        msg.space.i.subtype = (_Uint16t)cmd;
        return MsgSend(fd, &msg.space.i, sizeof msg.space.i, 0, 0);
    }

    case F_GETLK:
    case F_SETLK:
    case F_SETLKW:
        msg.lock.i.type = _IO_LOCK;
        msg.lock.i.combine_len = sizeof msg.lock.i;
        msg.lock.i.subtype = (_Uint32t)cmd;
        SETIOV(iov + 0, &msg.lock.i, sizeof msg.lock.i);
        SETIOV(iov + 1, va_arg(ap, flock_t *), sizeof(flock_t));
        iov[3] = iov[1];
        SETIOV(iov + 2, &msg.lock.o, sizeof msg.lock.o);
        return MsgSendv(fd, iov + 0, 2, iov + 2,
            (cmd == F_GETLK) ? 2 : 1);

    default:
        break;
    }

    errno = EINVAL;
    return -1;
}

int
fcntl(int fd, int cmd, ...)
{
    va_list ap;
    int ret;

    va_start(ap, cmd);
    ret = _vfcntl(fd, cmd, ap);
    va_end(ap);
    return ret;
}
