/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <errno.h>
#include <time.h>
#include <sys/iofunc.h>

int iofunc_time_update(iofunc_attr_t *attr)
{
    iofunc_mount_t          *mountp;

    if ((mountp = attr->mount)) {
        if (mountp->flags & _MOUNT_READONLY) {
            return EOK;
        }
        if ((mountp->flags & _MOUNT_NOATIME) && !(attr->flags &
            (IOFUNC_ATTR_DIRTY_MASK | IOFUNC_ATTR_MTIME |
             IOFUNC_ATTR_CTIME))) {
            return EOK;
        }
    }
    if (attr->flags & (IOFUNC_ATTR_ATIME | IOFUNC_ATTR_MTIME |
                       IOFUNC_ATTR_CTIME)) {
        time_t                  clockl = time(0);

        if (attr->flags & IOFUNC_ATTR_ATIME) {
            attr->atime = clockl;
        }
        if (attr->flags & IOFUNC_ATTR_MTIME) {
            attr->mtime = clockl;
        }
        if (attr->flags & IOFUNC_ATTR_CTIME) {
            attr->ctime = clockl;
        }
        attr->flags &= ~(uint32_t)(IOFUNC_ATTR_ATIME | IOFUNC_ATTR_MTIME |
                                    IOFUNC_ATTR_CTIME);
        attr->flags |= IOFUNC_ATTR_DIRTY_TIME;
    }
    return EOK;
}
