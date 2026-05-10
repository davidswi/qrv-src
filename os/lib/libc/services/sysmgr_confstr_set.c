/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <string.h>
#include <sys/qrv_core.h>
#include <sys/conf.h>
#include <sys/sysmgr.h>
#include <sys/sysmsg.h>

int
sysmgr_confstr_set(int cmd, int name, const char *str)
{
    sys_conf_t  msg;
    iov_t       iov[2];

    msg.i.type = _SYS_CONF;
    msg.i.subtype = _SYS_SUB_SET;
    msg.i.cmd = _CONF_STR | (unsigned)cmd;
    msg.i.name = name;
    msg.i.value = str ? (_Int64t)strlen(str) : 0;
    SETIOV(iov + 0, &msg.i, sizeof msg.i);
    SETIOV(iov + 1, str, msg.i.value);
    return MsgSendvnc(SYSMGR_COID, iov, 2, 0, 0);
}
