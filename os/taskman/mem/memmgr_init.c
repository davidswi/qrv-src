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

#include "mm_internal.h"
#include "pageman.h"
#include <log.h>

/*
 * Pageman (page manager) functions structure
 */
static tMemMgr pageman = {
    __PAGESIZE,
    0,
    sizeof(tAddress),

#undef MMF
#define MMF(r,f,p,e)	MMF_DEFN(r,f,p,e)
    MM_FUNCS(pageman)
};

/*
 * TODO: document
 */
static int memmgr_handler(message_context_t * mctp, int code, unsigned flags, void *handle)
{
    resmgr_context_t *ctp = (resmgr_context_t *) mctp;
    union {
        uint16_t type;
        mem_map_t map;
        mem_ctrl_t ctrl;
        mem_info_t info;
        mem_offset_t offset;
        mem_debug_info_t debug_info;
        mem_swap_t swap;
        mem_pmem_add_t add;
        mem_peer_t peer;
    } *msg = (void *) ctp->msg;
    tProcess *prp;
    tProcess *peer;
    tCredential *src;
    tCredential *dst;
    int status;

    // We are reply-blocked on proc, so prp cannot go away
    if (!(prp = proc_lookup_pid(ctp->info.pid))) {
        return proc_status(ctp, EL2HLT);
    }

    ctp->status = 0;

  peer_restart:
    ProcessBind(prp->pid);
    switch (msg->type) {
    case _MEM_PEER:
        ProcessBind(0);
        if (ctp->info.msglen <= msg->peer.i.peer_msg_len) {
            // no message following
            return proc_status(ctp, EINVAL);
        }
        // Have to lock the peer, since it might disappear on us otherwise
        if (msg->peer.i.pid == ctp->info.pid) {
            peer = prp;
        } else if (!(peer = proc_lock_pid((pid_t)msg->peer.i.pid))) {
            return proc_status(ctp, ESRCH);
        }
        if (peer->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_DESTROYALL | QRV_FLG_PROC_ZOMBIE)) {
            // Not allowed to do things with a peer process that's
            // terminating.
            if (peer != prp)
                proc_unlock(peer);
            return proc_status(ctp, ESRCH);
        }
        // You might be tempted to just adjust the msg pointer to after
        // the peer message. The problem is that the various memmgr_*
        // routines use msg as both an input and output area. If we just
        // add to 'msg', the reply message being built will go in the
        // wrong spot, since the proc_status() call down at the bottom
        // of this routine MsgReply's from the start of the message buffer.
        memmove(msg, (uint8_t *) msg + msg->peer.i.peer_msg_len,
                (size_t)(ctp->info.msglen - msg->peer.i.peer_msg_len));
        switch (msg->type) {
        case _MEM_MAP:
        case _MEM_CTRL:
            src = prp->cred;
            dst = peer->cred;
            if (!(src->info.euid == 0 ||
                  src->info.ruid == dst->info.ruid ||
                  src->info.ruid == dst->info.suid ||
                  src->info.euid == dst->info.ruid || src->info.euid == dst->info.suid)) {
                // Only root and processes with the same userid are allowed
                // to manipulate another process.
                if (peer != prp)
                    proc_unlock(peer);
                return proc_status(ctp, EPERM);
            }
            break;
        case _MEM_INFO:
        case _MEM_OFFSET:
        case _MEM_DEBUG_INFO:
            // always OK to look at another process
            break;
        default:
            if (peer != prp)
                proc_unlock(peer);
            return proc_status(ctp, EINVAL);
        }
        // Try again, with the peer process
        prp = peer;
        goto peer_restart;

    case _MEM_MAP:
        status = proc_wlock_adp(prp);
        CRASHCHECK(status == -1);
        status = memmgr_map(ctp, prp, &msg->map);
        break;

    case _MEM_CTRL:
        status = proc_wlock_adp(prp);
        CRASHCHECK(status == -1);
        status = memmgr_ctrl(prp, &msg->ctrl);
        break;

    case _MEM_INFO:
        status = proc_rlock_adp(prp);
        CRASHCHECK(status == -1);
        status = memmgr_info(ctp, prp, &msg->info);
        break;

    case _MEM_OFFSET:
        status = proc_rlock_adp(prp);
        CRASHCHECK(status == -1);
        status = memmgr_offset(ctp, prp, &msg->offset);
        break;

    case _MEM_DEBUG_INFO:
        status = proc_rlock_adp(prp);
        CRASHCHECK(status == -1);
        status = memmgr_debug_info(ctp, prp, &msg->debug_info);
        break;

    case _MEM_SWAP:
        // No swap device in QRV-OS
        ProcessBind(0);
        return proc_status(ctp, ENOSYS);

    case _MEM_PMEM_ADD:
        // Didn't really need the ProcessBind(prp->pid) up above,
        // but it makes the rest of the code faster to just go ahead
        // and undo it here
        ProcessBind(0);
        if (!proc_isaccess(NULL, &ctp->info)) {
            // Only 'root' is allowed to add memory, since passing
            // in bum values can cause us to crash.
            return proc_status(ctp, EPERM);
        }
        status = memmgr.pmem_add(msg->add.i.addr, msg->add.i.len);
        return proc_status(ctp, status);

    default:
        ProcessBind(0);
        return proc_status(ctp, ENOSYS);
    }

    ProcessBind(0);

    proc_unlock_adp(prp);

    if (prp->pid != ctp->info.pid) {
        // We're doing a peer process manipulation
        proc_unlock(prp);
    }

    return proc_status(ctp, status);
}

/*
 * Initialize memory manager.
 *
 * \note The original QNX code called object_register_data() here to embed
 *       tAddress inside process objects. That pattern requires registration before
 *       any process allocation, which was possible in monolithic procnto but not
 *       in QRV where kernel and taskman are separate binaries.
 *       tAddress is now allocated separately in pageman_mcreate().
 */
void memmgr_init(void)
{
    extern void pageman_init_mem(int phase);

    // Phase 0: initialize physical allocator, page tables, etc.
    // This sets restrict_user (needed for init_memmgr to switch vtable).
    pageman_init_mem(0);

    if (restrict_user != NULL) {
        // Switch to pageman
        if (!(SYSPAGE_ENTRY(cpuinfo)->flags & CPU_FLAG_MMU))
            crash();
        LOGF_D("%s: switching to pageman\n", __func__);
        memmgr = pageman;

        // Create the address space for the system manager process
        // (pid 1).  prp->memory is still NULL at this point.
        if (sysmgr_prp->memory == NULL) {
            int r = memmgr.mcreate(sysmgr_prp);
            if (r != EOK) {
                kprintf("memmgr_init: mcreate(sysmgr_prp) failed: %d\n", r);
                crash();
            }
        }
    }

    guardpagesize = memmgr.pagesize;
    devzero_init();
    devmem_init();
    memmgr_fd_init();

    // Redirect _MEMMGR_* messages to mem handler
    message_attach(dpp, NULL, _MEMMGR_BASE, _MEMMGR_MAX, memmgr_handler, NULL);

    // Initialize for any background processing that the memory
    // manager needs to do.
    memmgr.init_mem(1);
}


int memmgr_resize(tPathMgrObject * obj, size_t size)
{
    if (obj->mem.mm.flags & MM_SHMEM_SPECIAL) {
        return EINVAL;
    }
    return memmgr.resize(obj, size);
}
