/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/qrv_core.h>
#include <sys/resmgr.h>

int resmgr_msgread(resmgr_context_t *ctp, void *msg, int nbytes, int offset) {
    return MsgRead(ctp->rcvid, msg, nbytes, ctp->offset + offset);
}
