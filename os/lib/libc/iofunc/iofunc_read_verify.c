/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_read_verify(resmgr_context_t *ctp, io_read_t *msg,
                       iofunc_ocb_t *ocb, int *nonblock)
{

    if ((ocb->ioflag & _IO_FLAG_RD) == 0) {
        return EBADF;
    }

    if (IS32BIT(ocb->attr, ocb->ioflag) && S_ISREG(ocb->attr->mode) &&
        msg->i.nbytes != 0) {
        off64_t     off;

        off = ((msg->i.xtype & _IO_XTYPE_MASK) == _IO_XTYPE_OFFSET) ?
              ((struct _xtype_offset *)(&msg->i + 1))->offset : ocb->offset;
        if (off >= LONG_MAX)
            return(EOVERFLOW);
        if ((size_t)off + msg->i.nbytes > LONG_MAX)
            msg->i.nbytes = (size_t)(LONG_MAX - off);
    }

    if (nonblock) {
        *nonblock = _iofunc_isnonblock(ocb->ioflag, msg->i.xtype);
    }

    return EOK;
}
