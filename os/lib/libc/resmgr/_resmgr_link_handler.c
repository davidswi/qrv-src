/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <errno.h>
#include <sys/iomsg.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int _resmgr_link_handler(resmgr_context_t *ctp, resmgr_iomsgs_t *msg, struct link *link,
        struct _msg_info *info,
        int (*func)(resmgr_context_t *ctp, resmgr_iomsgs_t *msg, void *handle, void *ocb)) {
    struct binding              *binding;
    int                         status;

    // Lookup passed in handle
    if((binding = (struct binding *)_resmgr_handle(info, 0, _RESMGR_HANDLE_FIND)) == (void *)-1) {
        return ENXIO;
    }

    // Make sure they are the same device
    if(link->id != binding->id) {
        return ENXIO;
    }

    // Make sure they are from the same process
    if((status = _resmgr_access(ctp, info, 0, 0, 0, 0)) != EOK) {
        return status;
    }

    return func(ctp, msg, link->handle, (io_link_extra_t *)&binding->ocb);
}
