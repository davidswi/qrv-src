/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#define _FILE_OFFSET_BITS	64
#include <sys/memmsg.h>
#include <sys/procfs.h>
#include "mm_internal.h"


int memmgr_offset(resmgr_context_t * ctp, tProcess * prp, mem_offset_t * msg)
{
    paddr_t paddr;
    size_t len;
    procfs_mapinfo info;
    tPathMgrObject *obp;
    tPathMgrObject *fd_obp;
    size_t len_requested;
    size_t got;
    int fd;
    unsigned flags;

    len_requested = msg->i.len;
    switch (msg->i.subtype) {
    case _MEM_OFFSET_PT:
        flags = VI_PGTBL;
        goto get_info;
    case _MEM_OFFSET_PHYS:
        flags = VI_INIT;
      get_info:
        if (memmgr.vaddrinfo(prp, msg->i.addr, &paddr, &len, flags) == PROT_NONE) {
            return EACCES;
        }
        msg->o.offset = (off64_t)paddr;
        msg->o.fd = -1;
        break;

    case _MEM_OFFSET_FD:
        got = memmgr.mapinfo(prp, msg->i.addr, &info, NULL, 0, &obp, &fd, &len);
        if ((got == 0) || (msg->i.addr < info.vaddr) || (obp == NULL)) {
            return EACCES;
        }
        switch (obp->hdr.type) {
        case OBJECT_MEM_ANON:
            return EACCES;
        case OBJECT_MEM_TYPED:
        case OBJECT_MEM_SHARED:
        case OBJECT_MEM_FD:
            if (fd != NOFD) {
                // Check if 'fd' is still open and pointing at the object.
                if ((memmgr_find_object(ctp, prp, fd, NULL, &fd_obp) == EOK) && (fd_obp != NULL)) {
                    memobj_unlock(fd_obp);
                    if (fd_obp != obp)
                        fd = NOFD;
                } else {
                    fd = NOFD;
                }
            }
            msg->o.fd = fd;
            break;
        default:
            crash();
            break;
        }
        msg->o.offset = (off64_t)((size_t)info.offset + msg->i.addr - info.vaddr);
        break;
    default:
        return ENOSYS;
    }
    msg->o.size = min(len_requested, len);
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
}


