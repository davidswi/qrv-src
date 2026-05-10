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

#define _IOFUNC_OFFSET_BITS		64
#include <stdlib.h>
#include <stddef.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/iofunc.h>
#include <sys/netmgr.h>
#include "iofunc.h"

#define FIXCONST

int iofunc_lock(resmgr_context_t *ctp, io_lock_t *msg, iofunc_ocb_t *ocb,
                iofunc_attr_t *attr)
{
    /* "void *" is to keep Metware happy */
    flock_t *lockp = (flock_t *) (void *) (msg + 1);
    int (*attr_lock)(iofunc_attr_t *),(*attr_unlock)(iofunc_attr_t *);
    iofunc_funcs_t *funcs;
    iofunc_lock_list_t *head;
    off64_t start, end;
    int status;
    int cmd, toeof;

    if (lockp->l_type != F_RDLCK && lockp->l_type != F_WRLCK && lockp->l_type != F_UNLCK)
        return EINVAL;

    /* LP64: F_SETLK==F_SETLK64 etc., l_start/l_len are already 64-bit */
    cmd = (int) msg->i.subtype;
    switch (cmd) {
    case F_SETLK:
    case F_SETLKW:
        // If mandatory locks enabled, and locks exist, return an error
        if (PTR_VALUE(attr->lock_list, iofunc_lock_list_t)
            && (attr->mode & (S_IXGRP | S_ISGID)) == S_ISGID) {
            return EAGAIN;
        }
        switch (lockp->l_type) {
        case F_RDLCK:
            if ((ocb->ioflag & _IO_FLAG_RD) == 0) {
                return EBADF;
            }
            break;
        case F_WRLCK:
            if ((ocb->ioflag & _IO_FLAG_WR) == 0) {
                return EBADF;
            }
            break;
        case F_UNLCK:
            break;              //Nothing to check here ...
        default:
            break;
        }
        break;

    case F_GETLK:
        break;

    default:
        return EINVAL;
    }

    start = lockp->l_start;
    switch (lockp->l_whence) {
    case SEEK_SET:
        break;

    case SEEK_CUR:
        start += ocb->offset;
        break;

    case SEEK_END:
        start += attr->nbytes;
        break;

    default:
        return EINVAL;
    }

    if ((toeof = (lockp->l_len == 0))) {
        end = LONGLONG_MAX;
    } else if (lockp->l_len < 0) {
        end = start - 1;
        start += lockp->l_len;
    } else {
        end = lockp->l_len + start - 1;
    }

    if (start < 0 || end < 0)
        return EINVAL;
    if (IS32BIT(attr, ocb->ioflag) && (toeof ? start : end) > LONG_MAX)
        return EOVERFLOW;

    status = EOK;
    if (attr->mount == NULL || (funcs = attr->mount->funcs) == NULL
        || funcs->nfuncs < (offsetof(iofunc_funcs_t, attr_unlock) / sizeof(void *))
        || (attr_lock = funcs->attr_lock) == NULL
        || (attr_unlock = funcs->attr_unlock) == NULL) {
        attr_lock = iofunc_attr_lock, attr_unlock = iofunc_attr_unlock;
    }
    (void) (*attr_lock) (attr);
    (void) _iofunc_llist_lock(attr);
    head = attr->lock_list, PTR_UNLOCK(head);

    if (cmd == F_GETLK) {
        iofunc_lock_list_t *l;

        if (lockp->l_type == F_UNLCK) {
            status = EINVAL;
        } else
            if ((l =
                 _iofunc_lock_find(head, ctp->info.scoid, lockp->l_type, start, end))) {
            struct _client_info info;

            lockp->l_type = l->type;
            lockp->l_whence = SEEK_SET;
            lockp->l_start = l->start;
            if (l->end == LONGLONG_MAX) {
                lockp->l_len = 0;
            } else {
                lockp->l_len = (l->end - l->start) + 1;
            }
            memset(&info, 0, sizeof(info));
            ConnectClientInfo(l->scoid, &info, 0);
            lockp->l_pid = info.pid;
            lockp->l_sysid = netmgr_remote_nd(ctp->info.nd, info.nd);
        } else {
            lockp->l_type = F_UNLCK;
        }
    } else {
        iofunc_lock_list_t *l;

        if ((l = _iofunc_lock_find(head, ctp->info.scoid, lockp->l_type, start, end))) {
            if (cmd == F_SETLKW) {
                struct _iofunc_lock_blocked *b;

                //TODO: Do more than this, actually look at the entire locked list
                if (ctp->info.scoid == l->scoid) {
                    status = EDEADLK;
                } else if (!(b = malloc(sizeof *b)) ||
                           !(b->pflock = malloc(sizeof *lockp))) {
                    if (b) {
                        free(b);
                    }
                    status = ENOMEM;
                } else {
                    memcpy(b->pflock, lockp, sizeof(*lockp));
                    b->pflock->l_sysid = (_Uint32t) ctp->info.scoid;
                    b->rcvid = ctp->rcvid;
                    b->start = start;
                    b->end = end;

                    //Insert at the end of the list
                    if (!(b->next = l->blocked)) {
                        l->blocked = b;
                    } else {
                        while (b->next->next) {
                            b->next = b->next->next;
                        }
                        b->next->next = b;
                    }
                    b->next = NULL;

                    status = _RESMGR_NOREPLY;
                }
            } else {
                status = EAGAIN;
            }
        } else {
            status = _iofunc_lock(ctp, &head, lockp->l_type, start, end);
        }
    }

    PTR_LOCK(head), attr->lock_list = head;
    _iofunc_llist_unlock(attr);
    (void) (*attr_unlock) (attr);
    if (status != EOK) {
        return status;
    }

    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + sizeof *lockp);
}
