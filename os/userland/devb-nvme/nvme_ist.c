/*
 * QRV Operating System — devb-nvme: interrupt service thread.
 *
 * INTx today: one wire carries both admin-CQ and I/O-CQ completions,
 * and we drain both CQs on every wake.  The submitter side uses a
 * per-queue mutex/condvar gate (c->gate[0] for admin, c->gate[1] for
 * I/O) and issues at most one command per queue at a time, so the
 * IST side just latches the most recent CQE into the matching gate
 * and signals.  MSI-X will split admin onto vector 0 and I/O onto
 * vector 1; gate[] bookkeeping stays the same.
 *
 * The full hardware fence after the phase-bit check is the one we
 * saved as feedback_dma_poll_fence.md during v0.24 Phase 3c: on
 * RISC-V, plain loads of the CQE tail fields are NOT ordered with
 * the phase-bit read even with volatile, and __atomic_thread_fence
 * isn't enough either.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <pthread.h>
#include <sched.h>
#include <sys/qrv_core.h>

#include "nvme.h"

/*
 * Drain one CQ.  If a new completion is present, advance the head,
 * ring the CQ doorbell, latch (status, cid) into the matching gate
 * and signal.  Returns the number of CQEs consumed (0 or 1 in the
 * one-outstanding-command-per-queue model).
 */
static unsigned drain_cq(nvme_ctrl_t *c, uint32_t qid,
                         nvme_cqe_t *cq, uint32_t *head, uint8_t *phase,
                         uint32_t qdepth)
{
    volatile nvme_cqe_t *cqe = &cq[*head];
    uint16_t status = cqe->status;
    if ((status & 1u) != *phase)
        return 0;

    /* See feedback_dma_poll_fence.md: full hardware fence between
     * phase-bit check and CQE-tail / payload reads. */
    __asm__ __volatile__("fence rw,rw" ::: "memory");

    uint16_t done_cid = cqe->cid;
    uint16_t sf = (uint16_t)(status >> 1);

    *head = (*head + 1u) % qdepth;
    if (*head == 0)
        *phase ^= 1u;
    nvme_wr32(c, nvme_cq_dbl(c, qid), *head);

    unsigned gi = qid == 0 ? 0u : 1u;
    pthread_mutex_lock(&c->gate[gi].mtx);
    c->gate[gi].status = (uint16_t)(sf & 0x7FFFu);
    c->gate[gi].cid    = done_cid;
    c->gate[gi].done   = 1;
    pthread_cond_signal(&c->gate[gi].cv);
    pthread_mutex_unlock(&c->gate[gi].mtx);

    return 1;
}

static void *ist_thread(void *arg)
{
    nvme_ctrl_t *c = arg;

    /* Match devb-virtio / devc-ser8250: elevate above worker priority
     * so the IST preempts the dispatch thread when the device fires. */
    {
        struct sched_param sp = { 0 };
        sp.sched_priority = 21;
        (void)SchedSet(0, 0, SCHED_RR, &sp);
    }

    ThreadCtl(QRV_TCTL_IO, 0);
    c->iid = InterruptAttachThread((int)c->vector, 0);
    if (c->iid == -1) {
        fprintf(stderr, "devb-nvme: InterruptAttachThread(vector=%u) failed: %s\n",
                c->vector, strerror(errno));
        return NULL;
    }

    for (;;) {
        InterruptWait(0, NULL);
        /* Drain both CQs — INTx is shared.  Loop until both are quiet
         * so a burst of completions doesn't leave entries behind
         * between unmask/wait cycles. */
        unsigned drained;
        do {
            drained  = drain_cq(c, 0, c->acq, &c->acq_head, &c->acq_phase,
                                NVME_ADMIN_QDEPTH);
            drained += drain_cq(c, NVME_IO_QID, c->iocq, &c->iocq_head,
                                &c->iocq_phase, NVME_IO_QDEPTH);
        } while (drained > 0);
        InterruptUnmask((int)c->vector, c->iid);
    }
    return NULL;
}

int nvme_ist_start(nvme_ctrl_t *c)
{
    for (unsigned i = 0; i < 2; i++) {
        if (pthread_mutex_init(&c->gate[i].mtx, NULL) != 0 ||
            pthread_cond_init(&c->gate[i].cv, NULL) != 0) {
            fprintf(stderr, "devb-nvme: gate[%u] init failed\n", i);
            return -1;
        }
        c->gate[i].done = 0;
    }
    if (pthread_create(&c->ist_tid, NULL, ist_thread, c) != 0) {
        fprintf(stderr, "devb-nvme: pthread_create(ist) failed: %s\n",
                strerror(errno));
        return -1;
    }
    return 0;
}
