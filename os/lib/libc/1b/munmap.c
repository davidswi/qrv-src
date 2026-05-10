/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <inttypes.h>
#include <sys/qrv_core.h>
#include <sys/mman.h>
#include <sys/memmsg.h>

int munmap_flags(void *addr, size_t len, unsigned flags)
{
    mem_ctrl_t msg;

    msg.i.type = _MEM_CTRL;
    msg.i.subtype = _MEM_CTRL_UNMAP;
    msg.i.addr = (uintptr_t)addr;
    msg.i.len = len;
    msg.i.flags = flags;
    return MsgSendnc(MEMMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}

int munmap(void *addr, size_t len)
{
    return munmap_flags(addr, len, 0);
}
