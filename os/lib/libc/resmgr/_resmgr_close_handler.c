/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <sys/qrv_core.h>
#include <atomic.h>
#include <errno.h>
#include <sys/iomsg.h>
#include <sys/resmgr.h>
#include "resmgr.h"

void _resmgr_close_handler(resmgr_context_t *ctp, struct binding *binding) {

    if(atomic_sub_value(&binding->count, 1) == 1) {
        _resmgr_func_t  func;

        if((func = _resmgr_io_func(binding->funcs, _IO_RSVD_CLOSE_OCB))) {
            int                         id;

            id = ctp->rcvid;
            ctp->rcvid = 0;
            (void)func(ctp, 0, binding->ocb);
            ctp->rcvid = id;
        }
        free(binding);
    }
}
