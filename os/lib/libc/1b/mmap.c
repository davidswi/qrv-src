/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 *
 * _FILE_OFFSET_BITS is always 64 in QRV-OS (LP64).
 * mmap() is a static inline wrapper around mmap64() in <sys/mman.h>.
 */

#include <unistd.h>
#include <errno.h>
#include <inttypes.h>
#include <sys/qrv_core.h>
#include <sys/mman.h>
#include <sys/memmsg.h>

void *_mmap2(void *addr, size_t len, int prot, int flags, int fd,
             off64_t off, unsigned align, unsigned preload,
             void **base, size_t *size)
{
    mem_map_t msg;

    msg.i.type = _MEM_MAP;
    msg.i.zero = 0;
    msg.i.addr = (uintptr_t)addr;
    msg.i.len = len;
    msg.i.prot = (unsigned)prot;
    msg.i.flags = (unsigned)flags;
    msg.i.fd = fd;
    msg.i.offset = off;
    msg.i.align = align;
    msg.i.preload = preload;
    msg.i.reserved1 = 0;
    if (MsgSendnc(MEMMGR_COID, &msg.i, sizeof msg.i,
                  &msg.o, sizeof msg.o) == -1)
        return MAP_FAILED;
    if (base)
        *base = (void *)(uintptr_t)msg.o.real_addr;
    if (size)
        *size = msg.o.real_size;
    return (void *)(uintptr_t)msg.o.addr;
}

void *mmap64(void *addr, size_t len, int prot, int flags,
             int fd, off64_t off)
{
    return _mmap2(addr, len, prot, flags, fd, off, 0, 0, 0, 0);
}
