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

static const unsigned vec_offset[] = {
    offsetof(tProcess, chancons),
    offsetof(tProcess, fdcons),
    offsetof(tProcess, threads),
    offsetof(tProcess, timers),
};


void *nano_query(unsigned type, unsigned index1, int subtype, unsigned index2,
                 unsigned *next, void *objbuf, size_t objsize)
{
    tVector *vecp;
    void *obj;
    tProcess *prp;

    if ((vecp = vector_search(&query_vector, type, 0))) {
        switch (type) {
        case _QUERY_PROCESS:
            if (subtype == _QUERY_PROCESS_VECTOR) {
                while ((obj = prp = vector_search(vecp, PINDEX(index1), next))) {
                    if (next) {
                        if (PINDEX(prp->pid) == *next) {
                            break;
                        }
                        index1 = *next + 1;
                    } else {
                        if (prp->pid != index1) {
                            obj = 0;
                        }
                        break;
                    }
                }
            } else if ((obj = prp = vector_search(vecp, PINDEX(index1), 0)) && (prp->pid == index1)
                       && (index1 != 0)) {
                obj =
                    vector_search((tVector *) ((uintptr_t) prp +
                                              vec_offset[subtype - _QUERY_PROCESS_CHANCONS]),
                                  index2, next);
            } else {
                obj = NULL;
            }
            break;
        case _QUERY_INTERRUPT:
            obj = vector_search(vecp, index1, next);
            if (obj && objbuf) {
                struct interrupt_entry *iep = obj;
                struct interrupt_query_entry *iqep = objbuf;
                struct interrupt_level *ilp;

                /*
                 * Fill the query entry.  The generic memcpy below
                 * copies sizeof(interrupt_entry) bytes from the kernel
                 * object into iqep->info.  We then fill the extra
                 * user-visible fields (pid, tid, vector, event) that
                 * procfs reads from the query entry.
                 */
                if (iep->handler == NULL && iep->area != NULL) {
                    iqep->event = *(struct sigevent *)iep->area;
                }
                iqep->pid = iep->thread->process->pid;
                iqep->tid = (int)(iep->thread->tid + 1);
                ilp = &interrupt_level[iep->level];
                iqep->vector = ilp->info->vector_base + iep->level - ilp->level_base;

                objsize = sizeof(*iep);
            }
            break;
        default:
            obj = vector_search(vecp, index1, next);
            break;
        }

        if (obj && objbuf) {
            memcpy(objbuf, obj, objsize);
        }

        return (obj);
    }

    return (NULL);
}
