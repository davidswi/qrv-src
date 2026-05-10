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

#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/qrv_core.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_unblock(resmgr_context_t *ctp, iofunc_attr_t *attr)
{
    iofunc_lock_list_t *l;

    (void) _iofunc_llist_lock(attr);
    for (l = PTR_VALUE(attr->lock_list, iofunc_lock_list_t); l; l = l->next) {
        struct _iofunc_lock_blocked *p, **pp;
        struct _msg_info info;

        for (pp = &l->blocked; (p = *pp); pp = &p->next) {
            if (p->rcvid == ctp->rcvid &&
                MsgInfo_r(p->rcvid, &info) == EOK && (info.flags & QRV_MI_UNBLOCK_REQ)) {
                *pp = p->next;
                MsgError(p->rcvid, EINTR);
                free(p);
                _iofunc_llist_unlock(attr);
                return _RESMGR_NOREPLY;
            }
        }
    }
    _iofunc_llist_unlock(attr);
    return _RESMGR_DEFAULT;
}
