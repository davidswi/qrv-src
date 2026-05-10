/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <inttypes.h>
#include <sys/qrv_core.h>
#include <sys/procmgr.h>
#include <sys/procmsg.h>
#include <sys/netmgr.h>

int procmgr_session(uint32_t nd, pid_t sid, int id, unsigned event)
{
    proc_session_t msg;

    if (nd != ND_LOCAL_NODE) {
        errno = ENOREMOTE;
        return -1;
    }
    msg.i.type = _PROC_SESSION;
    msg.i.subtype = 0;
    msg.i.sid = sid;
    msg.i.id = id;
    msg.i.event = event;
    return MsgSendnc(PROCMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}
