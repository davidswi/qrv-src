/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/qrv_core.h>
#include <sys/resmgr.h>

int resmgr_msgreadv(resmgr_context_t *ctp, struct iovec *rmsg, int rparts, int offset) {
    return MsgReadv(ctp->rcvid, rmsg, rparts, ctp->offset + offset);
}
