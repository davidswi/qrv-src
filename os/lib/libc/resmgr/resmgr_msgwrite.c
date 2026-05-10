/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/qrv_core.h>
#include <sys/resmgr.h>

int resmgr_msgwrite(resmgr_context_t *ctp, const void *msg, int nbytes, int offset) {
    return MsgWrite(ctp->rcvid, msg, nbytes, offset);
}
