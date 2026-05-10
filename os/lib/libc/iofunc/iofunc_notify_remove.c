/*
 * iofunc_notify_remove() — remove notification entries for a client.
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

#include <stdlib.h>
#include <sys/iofunc.h>

/*
 * iofunc_notify_remove() - remove notify entries for a client
 *
 * @ctp: resmgr context (NULL = remove all entries)
 * @nop: array of iofunc_notify_t (INPUT / OUTPUT / OBAND)
 */
void iofunc_notify_remove(resmgr_context_t *ctp, iofunc_notify_t *nop)
{
    iofunc_notify_remove_strict(ctp, nop, 3);
}

/*
 * iofunc_notify_remove_strict() - remove notify entries, limited sources
 *
 * @ctp: resmgr context (NULL = remove all entries)
 * @nop: array of iofunc_notify_t
 * @lim: number of sources to scan
 */
void iofunc_notify_remove_strict(resmgr_context_t *ctp,
                                 iofunc_notify_t *nop, int lim)
{
    iofunc_notify_event_t *prev, *nep;
    int i;

    for (i = 0; i < lim; ++i) {
        prev = (iofunc_notify_event_t *)&(nop + i)->list;
        while ((nep = prev->next) != NULL) {
            if (!ctp ||
                (nep->scoid == ctp->info.scoid &&
                 nep->coid == ctp->info.coid)) {
                prev->next = nep->next;
                free(nep);
                /* nep freed; prev stays the same for next iteration */
            } else {
                prev = nep;
            }
        }
    }
}
