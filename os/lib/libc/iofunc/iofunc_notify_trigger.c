/*
 * iofunc_notify_trigger() — fire pending notification events.
 *
 * Original copyright:
 *     (c) 2007 QNX Software Systems. All Rights Reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <sys/iomsg.h>
#include <sys/iofunc.h>
#include <sys/resmgr.h>
#include <sys/siginfo.h>
#include "iofunc.h"

/*
 * iofunc_notify_trigger() - fire events for a single notify source
 *
 * @nop:   array of iofunc_notify_t
 * @cnt:   current count (e.g. bytes available)
 * @index: which source (IOFUNC_NOTIFY_INPUT / OUTPUT / OBAND)
 */
void iofunc_notify_trigger(iofunc_notify_t *nop, int cnt, int index)
{
    iofunc_notify_trigger_strict(NULL, nop, cnt, index);
}

/*
 * iofunc_notify_trigger_strict() - fire events, optionally filtering by ctp
 *
 * @ctp:   resmgr context (NULL = trigger all clients)
 * @nop:   array of iofunc_notify_t
 * @cnt:   current count (e.g. bytes available)
 * @index: which source (IOFUNC_NOTIFY_INPUT / OUTPUT / OBAND)
 */
void iofunc_notify_trigger_strict(resmgr_context_t *ctp,
                                  iofunc_notify_t *nop,
                                  int cnt, int index)
{
    iofunc_notify_event_t *nep;

    /* Trigger all events whose threshold count is reached. */
    nop += index;
    nop->cnt = INT_MAX;
    for (nep = nop->list; nep; nep = nep->next) {
        /* SIGEV_NONE also implies nep->cnt == INT_MAX */
        if (SIGEV_GET_TYPE(&nep->event) == SIGEV_NONE)
            continue;
        if ((ctp == NULL ||
             (ctp->info.scoid == nep->scoid &&
              ctp->info.coid == nep->coid)) && nep->cnt <= cnt) {
            if (SIGEV_GET_TYPE(&nep->event) >= SIGEV_SIGNAL &&
                SIGEV_GET_TYPE(&nep->event) <= SIGEV_PULSE &&
                nep->event.sigev_code == SI_NOTIFY) {
                nep->event.sigev_value.sival_int |=
                    (int)((unsigned)_NOTIFY_COND_INPUT << index);
                if (nep->flags & _NOTIFY_COND_EXTEN) {
                    nep->event.sigev_value.sival_int |=
                        (int)_NOTIFY_COND_EXTEN;
                    /*
                     * Don't have enough bits in sival_int for
                     * extended flags.  If they've asked for the
                     * extended events, it means they're expecting
                     * the code to be overwritten.
                     */
                    nep->event.sigev_code = (short)
                        -(int)(_NOTIFY_CONDE_RDNORM << index);
                }
            }
            (void)MsgDeliverEvent(nep->rcvid, &nep->event);
            nep->event.sigev_notify = SIGEV_NONE;
            nep->cnt = INT_MAX;
        }

        /* Calculate a new min cnt for the interrupt handler. */
        if (nop->cnt > nep->cnt)
            nop->cnt = nep->cnt;
    }
}
