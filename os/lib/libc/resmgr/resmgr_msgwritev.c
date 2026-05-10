/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <sys/qrv_core.h>
#include <sys/resmgr.h>

int resmgr_msgwritev(resmgr_context_t *ctp, const struct iovec *smsg, int sparts, int offset) {
    return MsgWritev(ctp->rcvid, smsg, sparts, offset);
}
