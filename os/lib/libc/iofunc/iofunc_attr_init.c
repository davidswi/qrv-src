/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <share.h>
#include <string.h>
#include <sys/iofunc.h>

void iofunc_attr_init(iofunc_attr_t *attr, mode_t mode, iofunc_attr_t *dattr,
                      struct _client_info *info)
{
    // zero the attribute
    memset(attr, 0x00, sizeof *attr);

    // if parent, make mount point the same
    attr->mount = dattr ? dattr->mount : 0;

    // flag all times as dirty
    attr->flags = IOFUNC_ATTR_DIRTY_TIME | IOFUNC_ATTR_MTIME |
                  IOFUNC_ATTR_ATIME | IOFUNC_ATTR_CTIME;

    // Use effective id's, if no info available use execution ids
    // and set mode and link count
    attr->uid = info ? info->cred.euid : getuid();
    attr->mode = mode;
    if (dattr && (dattr->mode & S_ISGID)) {
        attr->gid = dattr->gid;
        if (S_ISDIR(mode)) {
            attr->mode |= S_ISGID;
        }
    } else {
        attr->gid = info ? info->cred.egid : getgid();
    }

    attr->nlink = 1;
}
