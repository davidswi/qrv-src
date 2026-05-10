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
#include <stddef.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_close_dup(resmgr_context_t *ctp, io_close_t *msg, iofunc_ocb_t *ocb,
                     iofunc_attr_t *attr)
{
    if ((ocb->ioflag & (_IO_FLAG_RD | _IO_FLAG_WR))
        && (ocb->flags & IOFUNC_OCB_MMAP) == 0) {
        iofunc_lock_list_t *head, *p, **pp;
        int (*attr_lock)(iofunc_attr_t *),(*attr_unlock)(iofunc_attr_t *);
        iofunc_funcs_t *funcs;

        if (attr->mount == NULL || (funcs = attr->mount->funcs) == NULL
            || funcs->nfuncs < (offsetof(iofunc_funcs_t, attr_unlock) / sizeof(void *))
            || (attr_lock = funcs->attr_lock) == NULL
            || (attr_unlock = funcs->attr_unlock) == NULL) {
            attr_lock = iofunc_attr_lock, attr_unlock = iofunc_attr_unlock;
        }

        (void) (*attr_lock) (attr);
        (void) _iofunc_llist_lock(attr);
        head = attr->lock_list, PTR_UNLOCK(head);

        pp = &head;
        while ((p = *pp)) {
            if (p->scoid == ctp->info.scoid) {
                /* Remove any pending block on this scoid
                   TODO: Push this code into a purge scoid section
                   struct _iofunc_lock_blocked *tb, **pb;
                   for (tb=p->blocked, pb=&p->blocked;
                   tb;
                   tb=tb->next, pb = &tb->next) {
                   if (tblocked->pflock &&
                   tblocked->pflock->l_sysid == p->scoid) {
                   *pb = tb->next;
                   _iofunc_blocked_free(tb);
                   tb = *pb;
                   }
                   }
                 */

                (void) _iofunc_unlock_scoid(&head, p->scoid, p->start, p->end);
                /* Don't adjust the pointer, since it will now
                   be filled in assuming that unblock did it's
                   job properly and removed/unblocked items. */
            } else {
                pp = &p->next;
            }
        }

        PTR_LOCK(head), attr->lock_list = head;
        _iofunc_llist_unlock(attr);
        (void) (*attr_unlock) (attr);
    }
    return EOK;
}
