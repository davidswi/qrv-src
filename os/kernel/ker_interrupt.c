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

/*
 * InterruptAttachThread — attach the calling thread as an IST.
 *
 * The calling thread becomes the Interrupt Service Thread for the
 * given interrupt vector.  It must then call InterruptWait() in a
 * loop to process interrupts at thread level.
 *
 * The kernel auto-unmasks the interrupt on the first attach (unless
 * QRV_INTR_FLAGS_NO_UNMASK is set).
 */
int kdecl ker_interrupt_attach_thread(tThread *act,
                                      struct kerargs_interrupt_attach_thread *kap)
{
    unsigned intr;
    int level;
    int id;

    if ((kap->intr >= QRV_INTR_CLASS_SYNTHETIC) && (kap->intr <= QRV_HOOK_LAST)) {
        if (!kerisroot(act))
            return EPERM;
    } else {
        if (!(act->flags & QRV_FLG_THR_IOPRIV))
            return EPERM;
    }

    if ((level = get_interrupt_level(act, kap->intr)) == -1)
        return ENOERROR;
    intr = (unsigned)level;

    lock_kernel();
    id = interrupt_attach(intr, NULL, NULL, kap->flags);
    if (id >= 0) {
        SETKSTATUS(act, id);
    }
    return ENOERROR;
}


int kdecl ker_interrupt_detach(tThread *act, struct kerargs_interrupt_detach *kap)
{
    tInterrupt *itp;

    if (!(act->flags & QRV_FLG_THR_IOPRIV))
        return EPERM;

    itp = vector_lookup(&interrupt_vector, kap->id);
    if (itp == NULL)
        return ESRCH;

    if (itp->thread->process != act->process)
        return EPERM;

    interrupt_detach_entry(act->process, kap->id);

    return EOK;
}


int kdecl ker_interrupt_mask(tThread *act, struct kerargs_interrupt_mask *kap)
{
    int status;
    int level;

    if (!(act->flags & QRV_FLG_THR_IOPRIV))
        return EPERM;

    if ((level = get_interrupt_level(act, kap->intr)) == -1)
        return ENOERROR;

    lock_kernel();
    status = interrupt_mask((unsigned)level, vector_lookup(&interrupt_vector, kap->id));
    if (status == -1)
        kererr(act, EINVAL);
    SETKSTATUS(act, status);
    return ENOERROR;
}


int kdecl ker_interrupt_unmask(tThread *act, struct kerargs_interrupt_unmask *kap)
{
    int status;
    int level;

    if (!(act->flags & QRV_FLG_THR_IOPRIV))
        return EPERM;

    if ((level = get_interrupt_level(act, kap->intr)) == -1)
        return ENOERROR;

    lock_kernel();
    status = interrupt_unmask((unsigned)level, vector_lookup(&interrupt_vector, kap->id));
    if (status == -1)
        kererr(act, EINVAL);
    SETKSTATUS(act, status);
    return ENOERROR;
}


int kdecl ker_interrupt_wait(tThread *act, struct kerargs_interrupt_wait *kap)
{
    if (PENDCAN(TLS_FLAGS_SAFE(act))) {
        lock_kernel();
        SETKIP_FUNC(act, act->process->canstub);
        return ENOERROR;
    }

    if (act->flags & QRV_FLG_THR_INTR_PENDING) {
        lock_kernel();
        act->flags &= ~QRV_FLG_THR_INTR_PENDING;
        act->timeout_flags = 0;
        AP_MARK_THREAD_CRITICAL(act);
        return EOK;
    }

    if (kap->timeout) {
        return ENOTSUP;
    }

    if (IMTO(act, STATE_INTR)) {
        return ETIMEDOUT;
    }

    lock_kernel();
    SETKSTATUS(act, 0);
    act->state = STATE_INTR;
    _TRACE_TH_EMIT_STATE(act, INTR);
    block();
    return EOK;
}
