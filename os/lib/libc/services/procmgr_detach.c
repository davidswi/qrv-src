/*
 * procmgr_detach() — detach from parent process (stay resident).
 *
 * Sends _PROC_DETACH to taskman.  On success, the parent's
 * waitpid() is unblocked with the given status and this process
 * is reparented to pid 1.  The process continues running.
 *
 * License: Apache 2.0
 */

#include <errno.h>
#include <sys/qrv_core.h>
#include <sys/procmgr.h>
#include <sys/procmsg.h>

int procmgr_detach(int status)
{
    proc_detach_t msg;

    msg.i.type = _PROC_DETACH;
    msg.i.zero = 0;
    msg.i.status = status;
    return MsgSendnc(PROCMGR_COID, &msg.i, sizeof msg.i, 0, 0);
}
