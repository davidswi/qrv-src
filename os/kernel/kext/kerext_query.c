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


struct kerargs_query_object {
    unsigned type;
    unsigned index1;
    int subtype;
    unsigned index2;
    unsigned *next;
    void *objbuf;
    size_t objsize;
    unsigned restarts;
};

#define MAX_RESTARTS	10

static void kerext_query_object(void *data)
{
    struct kerargs_query_object *kap = data;
    tThread *act = get_active_thread(get_cpunum());
    void *obj;

    if (++kap->restarts > MAX_RESTARTS) {
        // The interrupt rate is high enough that we're not able to
        // complete the nano_query without restarting. Lock the kernel
        // so we can get the job done. Increases latency, but at least
        // we'll complete the operation
        lock_kernel();
    }
    obj = nano_query(kap->type, kap->index1, kap->subtype,
                     kap->index2, (unsigned *) kap->next, kap->objbuf, kap->objsize);
    lock_kernel();
    if ((obj != NULL)
        && (kap->type == _QUERY_PROCESS)
        && (kap->subtype == _QUERY_PROCESS_VECTOR)) {
        // We got a tProcess pointer back. We have to mark it as having a
        // query in-process so that the ProcessDestroy() code doesn't
        // free the memory for it while some other thread is looking at
        // the fields.
        ((tProcess *) obj)->querying = 1;
    }

    SETKSTATUS(act, obj);
}

void *QueryObject(unsigned type, unsigned index1, int subtype,
                  unsigned index2, unsigned *next, void *objbuf, size_t objsize)
{

    struct kerargs_query_object data;

    data.type = type;
    data.index1 = index1;
    data.subtype = subtype;
    data.index2 = index2;
    data.next = next;
    data.objbuf = objbuf;
    data.objsize = objsize;
    data.restarts = 0;
    return (void *) __Ring0(kerext_query_object, &data);
}


void QueryObjectDone(void *obj)
{
    // Who ever called QueryObject on a process is done looking at
    // the fields and it's OK for a ProcessDestroy() to happen
    ((tProcess *) obj)->querying = 0;
}

#include "ksymtab.h"
EXPORT_SYMBOL(QueryObject);
EXPORT_SYMBOL(QueryObjectDone);
