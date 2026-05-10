/*
 * kill() — send signal to process via pulse.
 *
 * In QRV, signals are delivered as pulses through the process's
 * system channel.  kill() sends a _PROC_KILL message to taskman,
 * which delivers a _PULSE_CODE_SIGNAL pulse to the target.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <signal.h>
#include <errno.h>
#include <sys/qrv_core.h>
#include <sys/procmsg.h>

int
kill(pid_t pid, int sig)
{
    proc_kill_t msg;

    msg.i.type = _PROC_KILL;
    msg.i.zero = 0;
    msg.i.pid = (_Int32t)pid;
    msg.i.signo = (_Int32t)sig;
    return MsgSendnc(PROCMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}

