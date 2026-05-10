/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 *
 * QRV-OS is always LP64 / _FILE_OFFSET_BITS==64, so pwrite == pwrite64.
 * The alias is provided by __ALIAS64 in <unistd.h>.
 */

#include <stddef.h>
#include <unistd.h>
#include <inttypes.h>
#include <sys/iomsg.h>

ssize_t pwrite64(int fd, const void *buff, size_t nbytes, off64_t offset)
{
    struct write_offset {
        struct _io_write      write;
        struct _xtype_offset  xoffset;
    } msg;
    iov_t iov[2];

    msg.write.type = _IO_WRITE;
    msg.write.combine_len =
        (short)(offsetof(struct write_offset, xoffset)
                + sizeof msg.xoffset);
    msg.write.nbytes = (_Int32t)nbytes;
    msg.write.xtype = _IO_XTYPE_OFFSET;
    msg.write.zero = 0;
    msg.xoffset.offset = offset;

    SETIOV(iov + 0, &msg,
           offsetof(struct write_offset, xoffset) + sizeof msg.xoffset);
    SETIOV(iov + 1, buff, nbytes);
    return MsgSendv(fd, iov, 2, 0, 0);
}
