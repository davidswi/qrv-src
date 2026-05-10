/*
 * QRV Operating System
 * SPDX-License-Identifier: Apache-2.0
 *
 * mem_offset64 / mem_offset / posix_mem_offset — translate virtual
 * address to physical address via the memory manager.
 *
 * On LP64, off_t == off64_t so the 32-bit overflow wrappers are
 * unnecessary; every entry point goes straight to the message path.
 */

#include <errno.h>
#include <inttypes.h>
#include <sys/qrv_core.h>
#include <sys/mman.h>
#include <sys/memmsg.h>

static int
_mem_offset(const void *addr, size_t len, off64_t *off,
            size_t *contig_len, int *fd, int subtype)
{
    mem_offset_t msg;

    msg.i.type = _MEM_OFFSET;
    msg.i.subtype = (uint16_t)subtype;
    msg.i.reserved = -1;
    msg.i.addr = (uintptr_t)addr;
    msg.i.len = len;
    if (MsgSendnc(MEMMGR_COID, &msg.i, sizeof msg.i,
                  &msg.o, sizeof msg.o) == -1)
        return -1;
    if (off)
        *off = msg.o.offset;
    if (contig_len)
        *contig_len = (size_t)msg.o.size;
    if (fd)
        *fd = msg.o.fd;
    return 0;
}

int mem_offset64(const void *addr, int fd, size_t len,
                 off64_t *off, size_t *contig_len)
{
    if (fd != NOFD) {
        errno = ENODEV;
        return -1;
    }
    return _mem_offset(addr, len, off, contig_len, NULL, _MEM_OFFSET_PHYS);
}

int posix_mem_offset64(const void *addr, size_t len,
                       off64_t *off, size_t *contig_len, int *fd)
{
    return _mem_offset(addr, len, off, contig_len, fd, _MEM_OFFSET_FD);
}
