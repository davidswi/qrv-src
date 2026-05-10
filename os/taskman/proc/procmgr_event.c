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

#include <sys/procmgr.h>
#include "externs.h"
#include "procmgr_internal.h"

static struct procmgr_event_entry {
    struct procmgr_event_entry *next;
    struct procmgr_event_entry **prev;
    int rcvid;
    unsigned flags;
    struct sigevent event;
} *event_list;

static kmutex_t event_mutex = KMUTEX_INITIALIZER;

/*
 * procmgr_event_del() deletes the event associated with <handle>
 *
 * If this is the last handle stored in the prp->events vector then the
 * vector is freed.
 *
 * This function assumes that the process <prp> is already locked.
 */
static int procmgr_event_del(tProcess * prp, int handle)
{
    struct procmgr_event_entry *p;
    tVector *events;

    if ((p = vector_lookup(prp->events, (unsigned)handle))) {
        vector_rem(prp->events, (unsigned)handle);

        mutex_lock(&event_mutex);
        LINK2_REM(p);
        mutex_unlock(&event_mutex);

        _sfree(p, sizeof *p);

        if (prp->events->nentries == prp->events->nfree) {
            events = prp->events;
            prp->events = NULL;
            vector_free(events);
            _sfree(events, sizeof(tVector));
        }
        return EOK;
    }
    return ESRCH;
}

/*
 * Destroy all procmgr events associated with this process
 *
 * Assumes that the process locked.
 */
void procmgr_event_destroy(tProcess * prp)
{
    int handle;

    for (handle = 0; prp->events != NULL; handle++) {
        (void) procmgr_event_del(prp, handle);
    }
}

/*
 * Deliver the sigevent associated with the event that matches <flags>
 */
void procmgr_trigger(unsigned flags)
{
    struct procmgr_event_entry *p;

    mutex_lock(&event_mutex);
    for (p = event_list; p; p = p->next) {
        if (p->flags & flags) {
            (void) MsgDeliverEvent(p->rcvid, &p->event);
        }
    }
    mutex_unlock(&event_mutex);
}

/* Handle the _PROC_EVENT type.
 *
 * Earlier versions only supported the _PROC_NOTIFY_EVENT and _PROC_NOTIFY_TRIGGER
 * subtypes.
 *
 * We support _PROC_NOTIFY_EVENT by assuming a handle of 0 for that type.
 */
int procmgr_event(resmgr_context_t * ctp, proc_event_t * msg)
{
    struct procmgr_event_entry *p;
    tProcess *prp;
    int handle = 0;
    int allocated = 0;
    proc_event_del_t *dmsg;

    switch (msg->i.subtype) {
    case _PROC_EVENT_NOTIFY_ADD:
        /* start searching at handle 1 - 0 is reserved for the legacy
         * _PROC_EVENT_NOTIFY
         */
        handle = 1;
        /* Fallthrough */
    case _PROC_EVENT_NOTIFY:
        if (!(prp = proc_lock_pid(ctp->info.pid))) {
            return ESRCH;
        }

        if (prp->events == NULL) {
            prp->events = _scalloc(sizeof(tVector));
            if (prp->events == NULL) {
                return proc_error(ENOMEM, prp);
            }
        }

        if (handle == 0 && msg->i.flags == 0) {
            /* legacy behaviour - this was how events got deleted in the old
             * system
             */
            procmgr_event_del(prp, 0);
        } else {
            if (handle == 0) {
                p = vector_lookup(prp->events, 0);
            } else {
                p = NULL;
            }
            if (p == NULL) {
                if (!(p = _scalloc(sizeof *p))) {
                    return proc_error(ENOMEM, prp);
                }
                handle = vector_add(prp->events, p, (unsigned)handle);
                if (handle == -1) {
                    _sfree(p, sizeof(*p));
                    return proc_error(ENOMEM, prp);
                }
                allocated = 1;
            }

            /*
             * Lock the mutex to prevent procmgr_trigger() from delivering
             * the event before all the necessary fields have been updated.
             */

            mutex_lock(&event_mutex);
            p->rcvid = ctp->rcvid;
            p->flags = msg->i.flags;
            p->event = msg->i.event;

            if (allocated != 0) {
                LINK2_BEG(event_list, p, struct procmgr_event_entry);
            }
            mutex_unlock(&event_mutex);
        }

        _RESMGR_STATUS(ctp, handle);
        return proc_error(EOK, prp);

    case _PROC_EVENT_NOTIFY_DEL:

        dmsg = (proc_event_del_t *) msg;

        if (!(prp = proc_lock_pid(ctp->info.pid))) {
            return ESRCH;
        }

        return proc_error(procmgr_event_del(prp, dmsg->i.id), prp);

        /* NOTREACHED */
        break;

    case _PROC_EVENT_TRIGGER:
        if (!proc_isaccess(0, &ctp->info)) {
            if (msg->i.flags & PROCMGR_EVENT_PRIVILEGED) {
                return EPERM;
            }
        }
        procmgr_trigger(msg->i.flags);
        return EOK;

    default:
        break;
    }
    return ENOSYS;
}
