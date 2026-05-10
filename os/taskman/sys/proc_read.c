/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <stddef.h>
#include <sys/iomsg.h>
#include <unistd.h>
#include "externs.h"

//FUTURE: Consider using a pread64() style message for this rather
//FUTURE: the combined lseek()/read(). Right now we have problems
//FUTURE: with file systems not supporting pread() (e.g. flash),
//FUTURE: and on the QNX4 FS pread() will turn off the read-ahead
//FUTURE: optimization. jgarvey's thinking about enabling read-ahead
//FUTURE: for contiguous pread's and there are PR's in the system
//FUTURE: about the FS's that don't support it, so maybe in a year
//FUTURE: or two we'll be able to switch. bstecher 2005/01/19.

ssize_t proc_read(int fd, void *buff, ssize_t nbytes, off64_t off)
{
    struct seek_read {
        struct _io_lseek lseek;
        struct _io_read read;
    } msg;
    ssize_t received;
    ssize_t got;

    msg.lseek.type = _IO_LSEEK;
    msg.lseek.combine_len = offsetof(struct seek_read, read) | _IO_COMBINE_FLAG;
    msg.lseek.offset = (_Uint64t) off;
    msg.lseek.whence = SEEK_SET;
    msg.lseek.zero = 0;
    msg.read.type = _IO_READ;
    msg.read.combine_len = sizeof msg.read;
    msg.read.nbytes = (size_t) nbytes;
    msg.read.xtype = _IO_XTYPE_NONE;
    msg.read.zero = 0;

    received =
        MsgSend(fd, &msg, offsetof(struct seek_read, read) + sizeof msg.read, buff,
                msg.read.nbytes);
    if (received == -1) {
        LOGF_D("proc_read: MsgSend(fd=%d, buff=%p, nbytes=%zu) FAILED errno=%d\n",
               fd, buff, msg.read.nbytes, errno);
        return -1;
    }

    /* deal with short reads */
    for (;;) {
        if (received >= nbytes)
            break;
        msg.read.nbytes = (size_t)(nbytes - received);
        got = MsgSend(fd, &msg.read, sizeof msg.read, (uint8_t *) buff + received, msg.read.nbytes);
        if (got == -1)
            return -1;
        if (got == 0)
            break;
        received += got;
    }

    return received;
}


