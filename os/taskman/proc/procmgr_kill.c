/*
 * procmgr_msg_kill — deliver a signal as a pulse to a target process.
 *
 * In QRV, signals are not handled by the kernel.  Instead, kill()
 * sends a _PROC_KILL message to taskman, which delivers a
 * _PULSE_CODE_SIGNAL pulse to the target process's system channel.
 * The target's system thread receives the pulse and invokes the
 * user-registered handler.
 *
 * License: Apache 2.0
 */

#include "externs.h"

/* Ring0 context for pulse delivery */
struct kerext_signal_args {
    tChannel *chp;
    int signo;
    pid_t sender_pid;
};

static void kerext_signal_deliver(void *arg)
{
    struct kerext_signal_args *kap = arg;
    /* Pack: bits 15..0 = signo, bits 31..16 = sender pid (low 16) */
    int value = (kap->sender_pid << 16) | (kap->signo & 0xFFFF);
    pulse_deliver(kap->chp, 10, _PULSE_CODE_SIGNAL, (uintptr_t)value, 0, 0);
}

/*
 * procmgr_msg_kill — handle _PROC_KILL message.
 *
 * \param ctp   resmgr context (ctp->info.pid = calling process)
 * \param msg   message with target pid and signal number
 * \return EOK on success, errno on failure
 */
int procmgr_msg_kill(resmgr_context_t *ctp, proc_kill_t *msg)
{
    tProcess *prp;
    pid_t target_pid = msg->i.pid;
    int signo = msg->i.signo;

    if (target_pid <= 0)
        return EINVAL;

    if (!(prp = proc_lock_pid(target_pid)))
        return ESRCH;

    if (!prp->sys_chp) {
        proc_unlock(prp);
        return ESRCH;
    }

    struct kerext_signal_args args = {
        .chp = prp->sys_chp,
        .signo = signo,
        .sender_pid = ctp->info.pid,
    };
    __Ring0(kerext_signal_deliver, &args);

    proc_unlock(prp);
    return EOK;
}
