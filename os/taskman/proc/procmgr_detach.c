/*
 * procmgr_msg_detach — detach a process from its parent ("stay resident").
 *
 * The calling process's parent is notified as if the child exited
 * (unblocking waitpid), and the process is reparented to pid 1.
 * The process continues running — its threads keep servicing
 * channels and dispatch loops.
 *
 * License: Apache 2.0
 */

#include "externs.h"
#include "procmgr_internal.h"

/*
 * kerext_reparent — move a process from its current parent to sysmgr_prp.
 * Runs in Ring0 context (interrupts disabled, kernel locked).
 */
struct reparent_args {
    tProcess *prp;
};

static void kerext_reparent(void *data)
{
    struct reparent_args *args = data;
    tProcess *prp = args->prp;
    tProcess *old_parent = prp->parent;
    tProcess *new_parent = sysmgr_prp;
    tProcess **pp;

    /* Unlink from old parent's child list */
    for (pp = &old_parent->child; *pp; pp = &(*pp)->sibling) {
        if (*pp == prp) {
            *pp = prp->sibling;
            break;
        }
    }
    --old_parent->num_processes;

    /* Link into new parent's child list */
    prp->parent = new_parent;
    prp->sibling = new_parent->child;
    new_parent->child = prp;
    ++new_parent->num_processes;
}

/*
 * procmgr_msg_detach — handle _PROC_DETACH message.
 *
 * \param ctp   resmgr context (ctp->info.pid = calling process)
 * \param msg   message with status field
 * \return EOK on success, errno on failure
 */
int procmgr_msg_detach(resmgr_context_t *ctp, proc_detach_t *msg)
{
    tProcess *prp;

    if (!(prp = proc_lock_pid(ctp->info.pid)))
        return ESRCH;

    /* Already detached? */
    if (prp->parent == sysmgr_prp) {
        proc_unlock(prp);
        return EOK;
    }

    /* Deliver status to parent's waitpid, mark NOZOMBIE */
    procmgr_nozombie(prp, msg->i.status);

    /* Reparent to pid 1 */
    struct reparent_args args = { .prp = prp };
    __Ring0(kerext_reparent, &args);

    proc_unlock(prp);
    return EOK;
}
