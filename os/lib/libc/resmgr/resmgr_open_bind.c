/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <errno.h>
#include <sys/qrv_core.h>
#include <sys/resmgr.h>
#include "resmgr.h"

int resmgr_open_bind(resmgr_context_t *ctp, void *ocb, const resmgr_io_funcs_t *funcs) {
    struct binding                  *binding;
    struct link                     *link;

    if (!(link = _resmgr_link_query(ctp->id, 1))) {
        errno = ENOENT;
        return -1;
    }

    if (!(binding = calloc(sizeof *binding, 1))) {
        errno = ENOMEM;
        return -1;
    }
    binding->count = 1;
    binding->id = link->id;
    binding->ocb = ocb;
    binding->funcs = funcs ? funcs : link->io_funcs;

    _resmgr_link_return(link, 1);

    if (_resmgr_handle(&ctp->info, binding, _RESMGR_HANDLE_SET) == (void *)-1) {
        free(binding);
        errno = EINVAL;
        return -1;
    }
    return 0;
}
