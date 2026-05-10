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

#include <atomic.h>
#include <pthread.h>
#include <sys/resmgr.h>
#include "resmgr.h"


struct link *_resmgr_link_query(int id, int countadj)
{
    register struct link *p;

    _mutex_lock(&_resmgr_io_table.mutex);
    for (p = _resmgr_link_list; p; p = p->next) {
        if (p->id == id && !(p->flags & _RESMGR_LINK_DETACHWAIT)) {
            atomic_add(&p->count, (unsigned) countadj);
            _mutex_unlock(&_resmgr_io_table.mutex);
            return p;
        } else if (p->id >= id) {
            break;
        }
    }
    _mutex_unlock(&_resmgr_io_table.mutex);
    return 0;
}

void _resmgr_link_return(struct link *link, int countadj)
{
    atomic_sub(&link->count, (unsigned) countadj);

    /* Any time that this flag is raised, then once the count
       drops below one we start signalling.  There can only be
       one person waiting at a time in any case, but they might
       have come in from a link handler.
     */
    if ((link->flags & _RESMGR_LINK_DETACHWAIT) && (link->count <= 1)) {
        pthread_sleepon_lock();
        (void) pthread_sleepon_broadcast(link);
        pthread_sleepon_unlock();
    }
}
