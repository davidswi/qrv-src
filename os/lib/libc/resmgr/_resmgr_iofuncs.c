/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/resmgr.h>
#include "resmgr.h"

const resmgr_io_funcs_t *_resmgr_iofuncs(resmgr_context_t *ctp, struct _msg_info *info) {
    struct binding              *binding;

    if((binding = (struct binding *)_resmgr_handle(info, 0, _RESMGR_HANDLE_FIND)) == (void *)-1) {
        return 0;
    }
    return binding->funcs;
}
