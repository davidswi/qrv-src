/*
 * lseek() — repositions file offset via MsgSend _IO_LSEEK.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <unistd.h>
#include <errno.h>
#include <sys/iomsg.h>

off_t lseek(int fd, off_t offset, int whence)
{
    io_lseek_t msg;
    off_t result;

    msg.i.type = _IO_LSEEK;
    msg.i.combine_len = sizeof(msg.i);
    msg.i.offset = (uint64_t)offset;
    msg.i.whence = (short)whence;
    msg.i.zero = 0;

    if (MsgSend_r(fd, &msg.i, sizeof(msg.i), &result, sizeof(result)) == -1)
        return (off_t)-1;

    return result;
}
