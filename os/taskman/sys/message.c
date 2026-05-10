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
#include <startup.h>
#include <kercpu.h>
#include <sched.h>

/* SMP bring-up: start secondary CPUs from message_start() */
extern void cpu_start_others(uintptr_t start);
extern void _smpstart(void);
extern char alives[];

static pthread_attr_t thread_attr;

static resmgr_attr_t resmgr_attr = {
    RESMGR_FLAG_CROSS_ENDIAN,   /* Flags */
    10,                         /* Max nparts */
    sizeof(union proc_msg_union)    /* Max message size required */
};


// Internal dispatch function to specify our own chid
void *_dispatch_create(int chid, unsigned flags);
// Internal dispatch function to specify receiving of pulses
dispatch_context_t *dispatch_block_receive_pulse(dispatch_context_t * ctp);

#ifdef CONFIG_TRACE_TASKMAN_MSGS
/*
 * Wrapper around dispatch_block() that logs each received message/pulse.
 * Used as the block_func in pool_attr so every MsgReceive wakeup is visible.
 */
static dispatch_context_t *taskman_dispatch_block(dispatch_context_t *ctp)
{
    ctp = dispatch_block(ctp);
    if (ctp) {
        message_context_t *mctx = &ctp->message_context;
        if (mctx->rcvid > 0) {
            kprintf("TM>  rcvid=%-6d pid=%-5d tid=%-2d type=0x%04x\n",
                    mctx->rcvid, mctx->info.pid, mctx->info.tid,
                    (unsigned)mctx->msg->type);
        } else if (mctx->rcvid == 0) {
            kprintf("TM>  pulse code=%-4d val=%d\n",
                    (int)mctx->msg->pulse.code,
                    (int)mctx->msg->pulse.value.sival_int);
        }
    }
    return ctp;
}
#define _TM_BLOCK_FN    taskman_dispatch_block
#else
#define _TM_BLOCK_FN    dispatch_block
#endif

static thread_pool_attr_t pool_attr = {
    NULL,                       /* Handle */
    _TM_BLOCK_FN,               /* Block function */
    NULL,                       /* Unblock func */
    dispatch_handler,           /* Handler function */
    dispatch_context_alloc,     /* Context allocation */
    dispatch_context_free,      /* Context free */
    &thread_attr,               /* Thread attribute struct */
    3,                          /* low water mark */
    1,                          /* increment */
    10,                         /* high water mark */
    75,                         /* maximum threads */
};

void message_init(void)
{
    int chid, coid;

    // Check if already initialized
    if (dpp != NULL) {
        return;
    }

    // allocate the system process main channel (MUST BE SYSMGR_CHID)
    chid = ChannelCreate(QRV_FLG_CHF_UNBLOCK | QRV_FLG_CHF_DISCONNECT);
    LOGF_T("message_init: ChannelCreate=%d (expect %d)\n", chid, SYSMGR_CHID);
    if (chid != SYSMGR_CHID) {
        crash();
    }

    // allocate the process manager connection (MUST BE SYSMGR_COID)
    coid = ConnectAttach(0, SYSMGR_PID, SYSMGR_CHID, SYSMGR_COID, 0);
    LOGF_T("message_init: ConnectAttach=0x%x (expect 0x%x)\n", coid, SYSMGR_COID);
    if (coid != SYSMGR_COID) {
        crash();
    }

    dpp = _dispatch_create(SYSMGR_CHID, DISPATCH_FLAG_NOLOCK);
    LOGF_T("message_init: _dispatch_create=%p\n", dpp);
    if (dpp == NULL) {
        crash();
    }

    // Init the resmgr sublayer with the right attributes
    if (resmgr_attach(dpp, &resmgr_attr, NULL, 0, 0, NULL, NULL, NULL) == -1) {
        LOGF_T("message_init: resmgr_attach FAILED\n");
        crash();
    }
    LOGF_T("message_init: OK, dpp=%p\n", dpp);
}

static thread_pool_t *tpp;
int message_start(void)
{
    message_init();

    // Init proc thread attributes
    (void) pthread_attr_init(&thread_attr);
    (void) pthread_attr_setstacksize(&thread_attr, __PAGESIZE * 2);

    pool_attr.handle = (void *) dpp;

    if ((tpp = thread_pool_create(&pool_attr, POOL_FLAG_RESERVE)) == NULL)
        crash();

    if (thread_pool_start(tpp) != EOK) {
        kprintf("FATAL: thread_pool_start failed\n");
        crash();
    }

    /*
     * Start APs AFTER pool threads are in the dispatch queue.
     * Starting them earlier causes races: APs call idle_pick_thread()
     * while the boot CPU is still creating threads.
     */
    cpu_start_others((uintptr_t)_smpstart);

    /*
     * Wait for APs to reach cpu_idle(), then kick them with IPI_RESCHED.
     * Pool threads were enqueued before the APs started, so the IPIs
     * from ready_default() were lost (harts weren't running yet).
     */
    {
        extern unsigned hart_ids[];
        for (unsigned _hi = 0; _hi < num_processors; _hi++) {
            unsigned h = hart_ids[_hi];
            if (h == get_cpunum())
                continue;
            while (!alives[h])
                __asm__ volatile("" ::: "memory");
            SENDIPI(h, IPI_RESCHED);
        }
    }

    /*
     * All kernel/taskman data structures are initialized and APs are
     * alive.  Let the scheduler dispatch threads to APs from now on.
     */
    extern int smp_dispatch_enabled;
    smp_dispatch_enabled = 1;

    /*
     * Wait until at least one pool thread is blocked in MsgReceive
     * on the SYSMGR channel.  Without this, user-space processes
     * started after message_start() would send messages to an empty
     * receive queue and block forever.
     */
    tChannel *chp = vector_lookup(&sysmgr_prp->chancons, SYSMGR_CHID);
    if (chp == NULL) {
        kprintf("FATAL: SYSMGR channel %d not found\n", SYSMGR_CHID);
        crash();
    }

    while (chp->receive_queue == NULL)
        sched_yield();

    LOGF_T("message_start: pool thread ready on channel %d\n", SYSMGR_CHID);
    return 0;
}


/*
 Control the thread pool by adding some extra threads when
 an operation is going to be performed that may block and
 then decrementing that thread count when required.
*/
int _thread_pool_reserve(thread_pool_t * pool, int wait_count);

/*
 Called before/after any blocking operation to reserve/
 create an extra operating thread.

 If wait_count >= 0 and there are less than wait_count threads
 waiting in the thread pool, then we create a new thread
 and wait for that thread to be going before we continue.

 If wait_count < 0 then the high water mark is decremented.

 We always adjust the high water mark to allow us to
 maintain a simplicity in the functionality.

 Returns 0 on success -1 on failure

*/

static int thread_pool_reserve(thread_pool_t * pool, int wait_count)
{
    if (getpid() != PROCMGR_PID) {
        return 0;
    } else {
        return (_thread_pool_reserve(pool, wait_count));
    }
}

int proc_thread_pool_reserve()
{
    /*
     * Reserve a spare dispatch worker before any blocking I/O.
     * Even in the pinned-thread model (no scheduler), this is needed:
     * when the calling worker blocks in MsgSendv, its CPU becomes free,
     * allowing the reserve thread to run and handle the reply.
     *
     * Without this, pulse handlers like bootimage_start that self-send
     * messages (sopen, spawn) through the same dispatch channel deadlock
     * non-deterministically when no other worker is in MsgReceive yet.
     */
    return thread_pool_reserve(tpp, 1);
}

int proc_thread_pool_reserve_done()
{
    return thread_pool_reserve(tpp, -1);
}
