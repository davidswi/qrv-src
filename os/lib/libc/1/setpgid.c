/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <sys/qrv_core.h>
#include <sys/procmsg.h>

int setpgid(pid_t pid, pid_t pgid)
{
    proc_setpgid_t msg;

    msg.i.type = _PROC_SETPGID;
    msg.i.pid = pid;
    msg.i.pgid = pgid;
    return MsgSendnc(PROCMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}
