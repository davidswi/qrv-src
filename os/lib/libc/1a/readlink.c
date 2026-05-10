/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <share.h>
#include <sys/iomsg.h>
#include <errno.h>

#ifndef PATH_MAX
#define PATH_MAX    1024
#endif

int
readlink(const char *path, char *buf, size_t bufsize)
{
    struct {
        struct _io_connect_link_reply    r;
        char                            path[PATH_MAX + 1];
    } msg;
    int fd, len;

    if ((fd = _connect(QRV_SIDE_CHANNEL, path, S_IFLNK, O_NOCTTY,
            SH_DENYNO, _IO_CONNECT_READLINK,
            0, 0, 0, 0, 0, 0, sizeof msg, &msg, 0)) == -1) {
        return -1;
    }
    ConnectDetach(fd);

    if (msg.r.path_len == 0)
        msg.r.path_len = (_Uint16t)strlen(msg.path);

    len = (int)min((size_t)msg.r.path_len, bufsize);
    memcpy(buf, msg.path, (size_t)len);

    if (msg.r.path_len < bufsize)
        buf[msg.r.path_len] = '\0';

    return len;
}
