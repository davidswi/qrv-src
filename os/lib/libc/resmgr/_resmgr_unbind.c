/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <errno.h>
#include <sys/resmgr.h>
#include <sys/qrv_core.h>
#include <atomic.h>
#include "resmgr.h"

int _resmgr_unbind(struct _msg_info *rep) {
    struct binding                  *binding;

    if((binding =_resmgr_handle(rep, NULL, _RESMGR_HANDLE_REMOVE_LOCK)) == (void *)-1)
        return -1;

    if(atomic_sub_value(&binding->count, 1) == 1)
        free(binding);


    return 0;
}
