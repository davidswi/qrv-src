/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_write_verify(resmgr_context_t *ctp, io_write_t *msg,
                        iofunc_ocb_t *ocb, int *nonblock)
{
    iofunc_attr_t               *attr;

    if ((ocb->ioflag & _IO_FLAG_WR) == 0) {
        return EBADF;
    }

    attr = ocb->attr;

    // read-only attribute may have been set since open() verifications
    if (attr->mount && (attr->mount->flags & _MOUNT_READONLY)) {
        return EROFS;
    }

    // write is not allowed on directories (checked in iofunc_open)
    if (S_ISDIR(attr->mode)) {
        return EISDIR;
    }

    if (IS32BIT(attr, ocb->ioflag) && S_ISREG(attr->mode) &&
        msg->i.nbytes != 0) {
        off64_t     off;

        off = ((msg->i.xtype & _IO_XTYPE_MASK) == _IO_XTYPE_OFFSET) ?
              ((struct _xtype_offset *)(&msg->i + 1))->offset :
              (ocb->ioflag & O_APPEND) ? ocb->attr->nbytes : ocb->offset;
        if (off >= INT32_MAX)
            return(EFBIG);
        if (off + msg->i.nbytes > INT32_MAX)
            msg->i.nbytes = (_Int32t)(INT32_MAX - off);
    }

    // knock down set-id-bits if executable and writing more than 0 bytes
    if ((attr->mode & (S_ISUID | S_ISGID | S_ISVTX)) && msg->i.nbytes &&
        (attr->mode & (S_IXUSR | S_IXGRP | S_IXOTH))) {
        int                     status;
        struct _client_info     info;

        // Get the client credentials
        if ((status = iofunc_client_info(ctp, ocb->ioflag, &info)) != EOK) {
            return status;
        }

        // Check for owner or appropriate privileges
        if ((status = iofunc_check_access(ctp, attr, 0, &info)) != EOK) {
            attr->mode &= ~(mode_t)(S_ISUID | S_ISGID | S_ISVTX);
            attr->flags |= IOFUNC_ATTR_DIRTY_MODE;
        }
    }

    if ((ocb->ioflag & O_APPEND) && msg->i.nbytes != 0 &&
        (msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_OFFSET) {
        ocb->offset = ocb->attr->nbytes;
    }

    if (nonblock) {
        *nonblock = _iofunc_isnonblock(ocb->ioflag, (int)msg->i.xtype);
    }

    return EOK;
}
