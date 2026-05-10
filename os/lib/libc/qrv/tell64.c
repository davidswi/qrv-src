/*
 * tell64 — return current file offset (QNX extension)
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <unistd.h>

off64_t tell64(int fd)
{
    return lseek64(fd, 0, SEEK_CUR);
}
