/*
 * dup() — duplicate file descriptor.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <unistd.h>
#include <fcntl.h>

int
dup(int fd)
{
    return fcntl(fd, F_DUPFD, 0);
}

int
dup2(int oldfd, int newfd)
{
    if (oldfd == newfd)
        return newfd;
    close(newfd);
    return fcntl(oldfd, F_DUPFD, newfd);
}
