/*
 * QRV Operating System — System Logger (slogger)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "externs.h"


int io_unblock(resmgr_context_t *ctp, io_pulse_t *msg, iofunc_ocb_t *ocb)
{
    struct waiting *wap, *wap_prev;
    struct slogdev *trp;

    // Remove from blocked readers.
    trp = (struct slogdev *) ocb->attr;
    wap_prev = (struct waiting *) &trp->waiting;
    for (; (wap = wap_prev->next); wap_prev = wap)
        if (wap->rcvid == ctp->rcvid) {
            wap_prev->next = wap->next;
            free(wap);
            return EINTR;
        }

    return _RESMGR_NOREPLY;
}
