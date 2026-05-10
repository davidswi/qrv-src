/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <inttypes.h>
#include <sys/qrv_core.h>
#include <sys/mman.h>
#include <sys/memmsg.h>

int mprotect(void *addr, size_t len, int prot)
{
    mem_ctrl_t msg;

    msg.i.type = _MEM_CTRL;
    msg.i.subtype = _MEM_CTRL_PROTECT;
    msg.i.addr = (uintptr_t)addr;
    msg.i.len = len;
    msg.i.flags = (unsigned)prot;
    return MsgSendnc(MEMMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}
