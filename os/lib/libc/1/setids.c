/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <sys/qrv_core.h>
#include <sys/procmsg.h>

static int _qnx_setids(pid_t pid, id_t eid, id_t rid, unsigned subtype)
{
    proc_getsetid_t msg;

    msg.i.type = _PROC_GETSETID;
    msg.i.subtype = (_Uint16t)subtype;
    msg.i.pid = pid;
    msg.i.eid = eid;
    msg.i.rid = rid;
    return MsgSendnc(PROCMGR_COID, &msg.i, sizeof msg.i,
                     &msg.o, sizeof msg.o);
}

int setuid(uid_t uid)
{
    if (uid == (uid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    return _qnx_setids(0, uid, (id_t)-1, _PROC_ID_SETUID);
}

int seteuid(uid_t uid)
{
    if (uid == (uid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    return _qnx_setids(0, uid, (id_t)-1, _PROC_ID_SETEUID);
}

int setreuid(uid_t rid, uid_t eid)
{
    return _qnx_setids(0, eid, rid, _PROC_ID_SETREUID);
}

int setgid(gid_t gid)
{
    if (gid == (gid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    return _qnx_setids(0, gid, (id_t)-1, _PROC_ID_SETGID);
}

int setegid(gid_t gid)
{
    if (gid == (gid_t)-1) {
        errno = EINVAL;
        return -1;
    }
    return _qnx_setids(0, gid, (id_t)-1, _PROC_ID_SETEGID);
}

int setregid(gid_t rid, gid_t eid)
{
    return _qnx_setids(0, eid, rid, _PROC_ID_SETREGID);
}
