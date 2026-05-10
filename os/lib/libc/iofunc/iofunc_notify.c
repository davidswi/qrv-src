/*
 * iofunc_notify() — arm/disarm/poll notification events on a resource manager.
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
#include <unistd.h>
#include <errno.h>
#include <sys/iomsg.h>
#include <sys/iofunc.h>
#include "iofunc.h"

/*
 * notify_lookup() - find or create a notify entry for rcvid
 *
 * @rcvid: receive ID of the client
 * @nop:   notify list head for one event source
 *
 * Returns the matching (or freshly allocated) entry, or NULL on ENOMEM.
 */
static iofunc_notify_event_t *
notify_lookup(int rcvid, iofunc_notify_t *nop)
{
    iofunc_notify_event_t *nep;

    /* A quick match and return will be the normal steady-state case. */
    for (nep = nop->list; nep; nep = nep->next) {
        if (nep->rcvid == rcvid)
            return nep;
    }

    if ((nep = malloc(sizeof(*nep))) == NULL)
        return NULL;

    nep->next = nop->list;
    nop->list = nep;

    return nep;
}

/*
 * iofunc_notify() - handle an _IO_NOTIFY message
 *
 * @ctp:        resmgr context
 * @msg:        the io_notify message from the client
 * @nop:        array of iofunc_notify_t (one per event source)
 * @trig:       bitmask of currently-satisfied conditions
 * @notifycnts: per-source threshold counts (NULL → all ones)
 * @armed:      output: nonzero if at least one source was armed (may be NULL)
 *
 * Returns the resmgr status code.
 */
int iofunc_notify(resmgr_context_t *ctp, io_notify_t *msg,
                  iofunc_notify_t *nop, int trig,
                  const int *notifycnts, int *armed)
{
    iofunc_notify_event_t *nep;
    unsigned msgflags, trig_u, ext;
    int i, action, dummy, lim;
    static const int ones[_NOTIFY_MAXCOND] = {
        1, 1, 1, 1, 1,
        1, 1, 1, 1, 1,
        1, 1, 1, 1, 1
    };

    if (notifycnts == NULL)
        notifycnts = ones;

    trig_u = (unsigned)trig;
    lim = 3;
    if (armed == NULL) {
        armed = &dummy;
    } else if (trig_u & _NOTIFY_COND_EXTEN) {
        lim = min(_NOTIFY_MAXCOND, *armed);
    }
    *armed = 0;

    /*
     * Set corresponding _NOTIFY_COND / _NOTIFY_CONDE bits
     * to catch clients that set either set in a single test.
     */
    trig_u |= trig_u << 28;
    trig_u &= ~(unsigned)_NOTIFY_COND_EXTEN;
    trig_u |= trig_u >> 28;

    /* Calculate trigger conditions and disarm each source. */
    action = msg->i.action;

    msgflags = msg->i.flags;
    ext = msgflags & (unsigned)_NOTIFY_COND_EXTEN;
    msgflags &= ~(unsigned)_NOTIFY_COND_EXTEN;

    if (action != _NOTIFY_ACTION_TRANARM) {
        trig_u &= msgflags;
    } else {
        /*
         * POSIX message queues only allow one transition arm (mq_notify)
         * at a time.  We apply the rule for all resource managers.
         */
        for (nep = nop[IOFUNC_NOTIFY_INPUT].list; nep; nep = nep->next) {
            if (SIGEV_GET_TYPE(&nep->event) != SIGEV_NONE) {
                if (nep->scoid != ctp->info.scoid ||
                    SIGEV_GET_TYPE(&msg->i.event) != SIGEV_NONE) {
                    return EBUSY;
                }
            }
        }
        trig_u = 0;
    }

    /*
     * trig now contains satisfied events as asked for by the client
     * (_NOTIFY_COND* or _NOTIFY_CONDE*).  We don't change this so that
     * the flags the client gets in the reply are the same as it sent.
     * However, we convert msgflags to the extended set (_NOTIFY_CONDE)
     * to facilitate an early out of the loop as clients will only ever
     * be looking past the first 3 events for poll().
     */
    msgflags |= msgflags >> 28;
    msgflags &= ((1 << _NOTIFY_MAXCOND) - 1);

    /* Lookup a notify entry for each source. */
    for (i = 0; i < lim && msgflags; i++, msgflags >>= 1, nop++) {
        /* Only affect sources specified */
        if ((msgflags & 1) == 0)
            continue;

        /* Lookup and create a notify entry if needed. */
        if ((nep = notify_lookup(ctp->rcvid, nop)) == NULL)
            return ENOMEM;

        nep->rcvid = ctp->rcvid;
        nep->scoid = ctp->info.scoid;
        nep->coid = ctp->info.coid;
        nep->flags = ext;

        /*
         * Arm each source if no triggers and not a straight poll,
         * otherwise ensure disarmed.
         */
        if (trig_u == 0 && action != _NOTIFY_ACTION_POLL) {
            nep->event = msg->i.event;

            if (action == _NOTIFY_ACTION_TRANARM) {
                nep->cnt = 0;
            } else {
                nep->cnt = notifycnts[i];
                *armed = 1;
            }

            if (nep->cnt < nop->cnt)
                nop->cnt = nep->cnt;
        } else {
            SIGEV_NONE_INIT(&nep->event);
            nep->cnt = INT_MAX;
        }
    }

    if ((msg->o.flags = (_Uint32t)trig_u))
        msg->o.flags |= (_Uint32t)ext;

    /* A poll tries to return status bits. */
    if (action & _NOTIFY_ACTION_POLL)   /* *_POLL or *_POLLARM */
        return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));

    if (trig_u || action != _NOTIFY_ACTION_CONDARM)
        return _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));

    return EAGAIN;
}
