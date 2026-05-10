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

#define VALID_CLOCKID(kap)	\
	switch((kap)->id) {		\
	case CLOCK_MONOTONIC:	\
	case CLOCK_REALTIME:	\
	case CLOCK_SOFTTIME:	\
		break;				\
	default:				\
		return EINVAL;		\
	}

// The "+ qtimeptr->nsec_inc" is to round us up to the
// next clock tick, since POSIX says we can't wait less
// than the specified amount.
#define POSIX_REL_ROUNDUP(rel)	((rel)+qtimeptr->nsec_inc)


int kdecl ker_timer_create(tThread * act, struct kerargs_timer_create *kap)
{
    tProcess *prp;
    tTimer *tip;
    int id;

    VALID_CLOCKID(kap);

    if (kap->event) {
        RD_VERIFY_PTR(act, kap->event, sizeof(*kap->event));
        RD_PROBE_INT(act, kap->event, sizeof(*kap->event) / sizeof(int));
    }

    prp = act->process;
    lock_kernel();

    // Allocate a timer entry.
    if ((tip = timer_alloc(prp)) == NULL) {
        return EAGAIN;
    }

    tip->clockid = (uint8_t) kap->id;
    if (kap->event != NULL) {
        tip->event = *kap->event;

        if (SIGEV_GET_TYPE(&tip->event) == SIGEV_PULSE) {
            tConnect *cop;
            tChannel *chp;

            // validate permission to send pulse as per MsgSendpulse()
            if ((cop = lookup_connect((unsigned)tip->event.sigev_coid)) == NULL
                || cop->type != TYPE_CONNECTION || (chp = cop->channel) == NULL) {
                timer_free(prp, tip);
                return EBADF;
            }
            if (!kerisusr(act, chp->process)) {
                timer_free(prp, tip);
                return ENOERROR;
            }
        }
    } else {
        /* No event specified — reject (signals removed, must use SIGEV_PULSE) */
        timer_free(prp, tip);
        return EINVAL;
    }

    /* Reject signal-based timer events — use SIGEV_PULSE */
    switch (SIGEV_GET_TYPE(&tip->event)) {
    case SIGEV_SIGNAL:
    case SIGEV_SIGNAL_CODE:
    case SIGEV_SIGNAL_THREAD:
        timer_free(prp, tip);
        return EINVAL;
    default:
        break;
    }

    tip->flags &= (uint8_t)~QRV_TI_ACTIVE;
    tip->flags |= QRV_TI_TARGET_PROCESS;
    // Add the channel to the process's timers vector.
    if ((id = vector_add(&prp->timers, tip, 0)) == -1) {
        timer_free(prp, tip);
        return EAGAIN;
    }

    if (kap->event == NULL) {
        // POSIX says that with a NULL sigevent, the value field of
        // the signal should be the timer id.
        tip->event.sigev_value.sival_int = id;
    }
    // Put the timer id in the top 16 bits of the notify type
    // It will be used in intrevent_drain() to adjust overruns
    // interevent_exe() will only look at the lower 16 bits.
    tip->event.sigev_notify += (id + 1) << 16;

    SETKSTATUS(act, id);
    return ENOERROR;
}


/*
 * _timer_destroy — internal variant with explicit process pointer.
 * Called under the kernel lock (via __Ring0).
 */
int _timer_destroy(tProcess *prp, int id)
{
    tTimer *tip;

    if ((tip = vector_rem(&prp->timers, (unsigned)id)) == NULL)
        return EINVAL;
    timer_deactivate(tip);
    timer_free(prp, tip);
    return EOK;
}

int kdecl ker_timer_destroy(tThread * act, struct kerargs_timer_destroy *kap)
{
    tProcess *prp;
    tTimer *tip;
    int id = kap->id;

    prp = act->process;
    lock_kernel();

    // Remove the timer from the process's timer vector.
    if ((tip = vector_rem(&prp->timers, (unsigned)id)) == NULL) {
        return EINVAL;
    }
    // If timer active we must unlink it from the list of active timers.
    timer_deactivate(tip);

    // Release the timer entry.
    timer_free(prp, tip);

    return EOK;
}


int kdecl ker_timer_settime(tThread * act, struct kerargs_timer_settime *kap)
{
    tTimer *tip;
    struct _itimer left;

    /*Prevent lint from complaining about an uninitialized var. */
    left.nsec = 0;
    left.interval_nsec = 0;

    // Make sure timer is valid.
    if ((tip = vector_lookup(&act->process->timers, (unsigned)kap->id)) == NULL) {
        return EINVAL;
    }
    RD_VERIFY_PTR(act, kap->itime, sizeof(*kap->itime));
    RD_PROBE_INT(act, kap->itime, sizeof(*kap->itime) / sizeof(int));

    if (kap->oitime) {
        WR_VERIFY_PTR(act, kap->oitime, sizeof(*kap->oitime));
        WR_PROBE_INT(act, kap->oitime, sizeof(*kap->oitime) / sizeof(int));
        lock_kernel();
        timer_remaining(tip, &left);
    }
    lock_kernel();


    // If the timer is active we must unlink it from the list of active timers.
    // To let the user know if a real event was queued, we adjust the time left.
    // If nsec is zero, we guarantee the event was queued.
    if (!timer_deactivate(tip)) {
        left.nsec = 0;
    } else if (!left.nsec) {
        left.nsec = 1;
    }

    // Check for timer disable (nsec == 0).
    if (kap->itime->nsec != 0) {
        tip->flags &= (uint8_t)~QRV_TI_TOD_BASED;
        if (kap->flags & TIMER_ABSTIME) {
            tip->flags |= QRV_TI_ABSOLUTE;
            tip->itime.nsec = kap->itime->nsec;
            if (tip->clockid != CLOCK_MONOTONIC) {
                tip->flags |= QRV_TI_TOD_BASED;
            }
        } else {
            tip->flags &= (uint8_t)~(QRV_TI_ABSOLUTE | QRV_TI_TOD_BASED);
            SNAP_TIME_INLINE(tip->itime.nsec, 0);
            tip->itime.nsec += POSIX_REL_ROUNDUP(kap->itime->nsec);
        }

        // Save interval of the timer (repeat rate). This may be zero.
        tip->itime.interval_nsec = kap->itime->interval_nsec;
        tip->flags &= (uint8_t)~QRV_TI_EXPIRED;

        // Set the thread to use for delivery
        tip->thread = act;

        timer_activate(tip);
    }

    if (kap->oitime) {
        *kap->oitime = left;
    }

    return EOK;
}


int kdecl ker_timer_info(tThread * act, struct kerargs_timer_info *kap)
{
    tTimer *tip;
    tProcess *prp;
    unsigned id;
    struct _timer_info *inp = kap->info;

    // Lookup process.
    prp = kap->pid ? lookup_pid(kap->pid) : act->process;
    if (prp == NULL) {
        return ESRCH;
    }

    // Check for perms.
    if ((kap->flags & QRV_TIMER_RESET_OVERRUNS) && !kerisusr(act, prp)) {
        return ENOERROR;
    }

    // Make sure timer is valid.
    id = (unsigned) kap->id;
    tip = vector_search(&prp->timers, id, (kap->flags & QRV_TIMER_SEARCH) ? &id : NULL);
    if (tip == NULL) {
        return EINVAL;
    }

    if (inp) {
        WR_VERIFY_PTR(act, inp, sizeof(*inp));
        WR_PROBE_INT(act, &inp->otime, sizeof(inp->otime) / sizeof(int));
        inp->event = tip->event;
        inp->event.sigev_notify &= 0xffff;  // Turn off timer id in top 16 bits
        inp->notify = inp->event.sigev_notify;
        inp->flags = tip->flags;
        inp->overruns = tip->overruns;
        if (tip->flags & QRV_TI_TARGET_PROCESS) {
            inp->tid = 0;
        } else {
            inp->tid = (int32_t)(tip->thread->tid + 1); /* 1-based POSIX tid */
        }
        inp->clockid = tip->clockid;
        inp->itime = tip->itime;
        lock_kernel();
        timer_remaining(tip, &inp->otime);
    }

    lock_kernel();

    // Clear overruns
    if (kap->flags & QRV_TIMER_RESET_OVERRUNS) {
        tip->overruns = 0;
    }

    SETKSTATUS(act, id);
    return ENOERROR;
}


int kdecl ker_timer_alarm(tThread * act, struct kerargs_timer_alarm *kap)
{
    /* alarm() depends on SIGALRM delivery — signals removed */
    (void)act; (void)kap;
    return ENOSYS;
}


int kdecl ker_timer_timeout(tThread * act, struct kerargs_timer_timeout *kap)
{
    tTimer *tip;
    unsigned tls_flags;
    int id = (int) kap->id;     // kap->id may be corrupted by SETKSTATUS

    VALID_CLOCKID(kap);

    if (kap->ntime) {
        RD_VERIFY_PTR(act, kap->ntime, sizeof(*kap->ntime));
        RD_PROBE_INT(act, kap->ntime, sizeof(*kap->ntime) / sizeof(int));
    }

    if (kap->event) {
        RD_VERIFY_PTR(act, kap->event, sizeof(*kap->event));
        RD_PROBE_INT(act, kap->event, sizeof(*kap->event) / sizeof(int));
    }

    if ((kap->timeout_flags & (1 << STATE_NANOSLEEP)) && kap->otime) {
        WR_VERIFY_PTR(act, kap->otime, sizeof(*kap->otime));
        WR_PROBE_OPT(act, kap->otime, sizeof(*kap->otime) / sizeof(int));
    }

    tls_flags = TLS_FLAGS_SAFE(act);

    lock_kernel();

    // Return prev flags and load new flags.
    SETKSTATUS(act, act->timeout_flags);
    act->timeout_flags = kap->timeout_flags & QRV_FLG_TIMEOUT_MASK;

    // If no ntime is provided they don't want to block at all.
    if (kap->ntime == NULL || timer_past(id, (int)kap->timeout_flags, kap->ntime))
        act->timeout_flags |= QRV_FLG_TIMEOUT_IMMEDIATE;

    // Is there already a timeout timer inplace? If so replace it.
    if ((tip = act->timeout)) {
        if (tip->flags & QRV_TI_ACTIVE)
            crash();
        if (kap->timeout_flags == 0) {
            // Delete the timer.
            act->timeout = NULL;
            timer_free(act->process, tip);
            return ENOERROR;
        }
    } else if (kap->timeout_flags) {
        if ((act->timeout = tip = timer_alloc(act->process)) == NULL) {
            return EAGAIN;
        }
    } else {
        return ENOERROR;
    }

    tip->clockid = (uint8_t) id;
    tip->thread = act;
    if (kap->event == NULL) {
        tip->event.sigev_notify = SIGEV_UNBLOCK;
    } else {
        tip->event = *kap->event;
    }
    tip->itime.interval_nsec = 0;
    if (kap->ntime) {
        tip->flags &= (uint8_t)~QRV_TI_TOD_BASED;
        if (kap->timeout_flags & (uint32_t)TIMER_ABSTIME) {
            tip->flags |= QRV_TI_ABSOLUTE;
            tip->itime.nsec = *kap->ntime;
            if (tip->clockid != CLOCK_MONOTONIC)
                tip->flags |= QRV_TI_TOD_BASED;
        } else {
            tip->flags &= (uint8_t)~(QRV_TI_ABSOLUTE | QRV_TI_TOD_BASED);
            SNAP_TIME_INLINE(tip->itime.nsec, 0);

            tip->itime.nsec += POSIX_REL_ROUNDUP(*kap->ntime);
        }
    }

    // Must remember address to save time left if a signal hits us.
    if (act->timeout_flags & (1 << STATE_NANOSLEEP)) {

        if (PENDCAN(tls_flags)) {
            SETKIP_FUNC(act, act->process->canstub);
            return ENOERROR;
        }

        act->args.to.timeptr = kap->otime;  // Save return time ptr.
        SETKSTATUS(act, 0);
        act->state = STATE_NANOSLEEP;
        _TRACE_TH_EMIT_STATE(act, NANOSLEEP);
        block();
    }
    return ENOERROR;
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(_timer_destroy);
#endif
