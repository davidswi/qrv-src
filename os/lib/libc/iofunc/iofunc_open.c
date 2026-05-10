/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <share.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_open(resmgr_context_t *ctp, io_open_t *msg, iofunc_attr_t *attr,
                iofunc_attr_t *dattr, struct _client_info *info)
{
    struct _client_info         buff;
    int                         status;

    // Get credential info
    if (!info && (status = iofunc_client_info(ctp, (int)msg->connect.ioflag,
                                              info = &buff)) != EOK) {
        return status;
    }

    return _iofunc_open(ctp, msg, attr, dattr, info);
}
