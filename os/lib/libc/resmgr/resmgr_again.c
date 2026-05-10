/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <sys/dispatch.h>
#include "resmgr.h"
#include "dispatch/dispatch.h"

int resmgr_msg_again(resmgr_context_t *ctp, int rcvid) {
    if(MsgInfo(rcvid, &ctp->info) == -1) {
        return -1;
    }

    if((int)(ctp->info.msglen = (_Uint32t)MsgRead(ctp->rcvid = rcvid, ctp->msg,
            (int)ctp->msg_max_size, 0)) == -1) {
        return -1;
    }

    (void)MsgCurrent(rcvid);

    _resmgr_handler(ctp);

    return 0;
}
