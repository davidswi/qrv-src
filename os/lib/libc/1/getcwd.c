/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <fcntl.h>
#include <unistd.h>
#include <stdlib.h>
#include <limits.h>
#include <string.h>
#include <errno.h>
#include <malloc.h>
#include <sys/iomsg.h>
#include "connect.h"

#ifndef PATH_MAX
#define PATH_MAX    1024
#endif

char *
getcwd(char *buf, size_t size)
{
    struct _connect_ctrl    ctrl;
    struct _io_connect      msg;
    int                     fd;
    size_t                  len;
    char                    *save;
    int                     saved_errno;

    if (buf != NULL && size <= 0) {
        errno = EINVAL;
        return 0;
    }

    if ((save = buf) == NULL &&
        (buf = malloc(size = PATH_MAX + 1)) == NULL) {
        errno = ENOMEM;
        return 0;
    }

    memset(&ctrl, 0x00, sizeof ctrl);
    ctrl.base = QRV_SIDE_CHANNEL;
    ctrl.path = buf;
    ctrl.pathsize = (int)size;
    ctrl.flags = _IO_CONNECT_RET_CHROOT;
    ctrl.flags |= FLAG_NO_SYM;
    ctrl.send = MsgSendvnc;
    ctrl.msg = &msg;

    memset(&msg, 0x00, sizeof msg);
    msg.ioflag = O_LARGEFILE | O_NOCTTY;
    msg.subtype = _IO_CONNECT_COMBINE_CLOSE;

    saved_errno = errno;
    if ((fd = _connect_ctrl(&ctrl, ".", 0, 0)) == -1) {
        if (save == NULL)
            free(buf);
        return 0;
    }
    errno = saved_errno;
    ConnectDetach(fd);

    if (buf[0] == '\0') {
        errno = ERANGE;
        if (save == NULL)
            free(buf);
        return 0;
    }

    /* Return path relative to last chroot */
    if (ctrl.chroot_len > 0) {
        len = strlen(buf);
        if (ctrl.chroot_len == len) {
            strlcpy(buf, "/", size);
        } else {
            memmove(buf, buf + ctrl.chroot_len,
                (len + 1) - ctrl.chroot_len);
        }
    }

    return buf;
}
