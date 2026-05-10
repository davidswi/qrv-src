/*
 * QRV Operating System — System Logger (slogger)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "externs.h"


int io_notify(resmgr_context_t *ctp, io_notify_t *msg, iofunc_ocb_t *ocb)
{
    int trig;
    struct slogdev *trp;

    trig = 0;

    trp = (struct slogdev *) ocb->attr;
    if (trp->cnt)
        trig |= _NOTIFY_COND_INPUT;

    return iofunc_notify(ctp, msg, trp->notify, trig, 0, 0);
}
