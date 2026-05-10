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

#include "externs.h"

void rdecl connect_detach(tConnect * cop, unsigned prio)
{
    tChannel *chp;

    if ((cop->flags & COF_VCONNECT) == 0) {
        // Inform the server that the connection has been dropped via a pulse.
        chp = cop->channel;
        if (chp) {
            if (chp->flags & QRV_FLG_CHF_DISCONNECT) {
                // Tell the server.
                _TRACE_COMM_EMIT_SPULSE_DIS(cop, cop->scoid | QRV_SIDE_CHANNEL,
                                            prio | _PULSE_PRIO_BOOST);
                pulse_deliver(chp, prio | _PULSE_PRIO_BOOST, _PULSE_CODE_DISCONNECT, 0,
                              cop->scoid | (int)QRV_SIDE_CHANNEL, 0);
                // The client is no longer associated with the connection.
                // Setting process to NULL will allow lookup_rcvid()
                // to fail if further operations are attempted on the rcvid.
                cop->process = 0;
                return;
            } else {
                // Remove the connection from the servers channels vector.
                vector_rem(&chp->process->chancons, cop->scoid);
            }
        }
    } else {
        LINK1_REM(cop->un.lcl.cop->next, cop, tConnect);
        if (--cop->un.lcl.cop->links == 0) {
            connect_detach(cop->un.lcl.cop, prio);
        }
    }

    // Release the connection back to the free pool.
    object_free(cop->process, &connect_souls, cop);
}



void rdecl connect_coid_disconnect(tConnect * cop, tChannel * chp, unsigned prio)
{
    unsigned i, flag = 0;
    tConnect *cop2;
    tVector *vec;

    if ((chp->flags & QRV_FLG_CHF_COID_DISCONNECT) == 0)
        return;

    for (vec = &chp->process->fdcons;;) {
        for (i = 0; i < vec->nentries; ++i) {
            if (VECP2(cop2, vec, i) == cop) {
                _TRACE_COMM_EMIT_SPULSE_DEA(cop, (-1), prio);
                pulse_deliver(chp, prio, _PULSE_CODE_COIDDEATH, (unsigned)i | (unsigned)flag, -1, 0);
            }
        }

        if (vec == &chp->process->chancons)
            break;

        vec = &chp->process->chancons;
        flag = QRV_SIDE_CHANNEL;
    }
}
