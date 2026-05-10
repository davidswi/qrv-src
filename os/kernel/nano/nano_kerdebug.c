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
extern const char timestamp[];

static const struct kdebug_private private = {
    0,
    actives,
    aspaces_prp,
    (void **) &intrespsave,
    (struct kdebug_vector_entry *) &process_vector,
    KDEBUG_VECTOR_VER,
    offsetof(tThread, tid),
    offsetof(tThread, reg),
    offsetof(tThread, process),
    offsetof(tProcess, pid),
    offsetof(tProcess, debug_name),
    sizeof(void *) * 3,         // must match kernel.s
    offsetof(tProcess, threads),
    offsetof(tProcess, kdebug),
    offsetof(tThread, priority),
    offsetof(tProcess, memory),
};

SMP_SPINVAR(static, kdebug_slock);


unsigned
kdebug_vtop(struct kdebug_entry *entry, uintptr_t vaddr, paddr64_t * paddrp, paddr64_t * sizep)
{
    tProcess *prp;
    paddr_t paddr;
    size_t size;
    unsigned r;

    if (entry) {
        prp = (entry->type == KDEBUG_TYPE_PROCESS) ? (tProcess *) entry->ptr : 0;
    } else {
        if (!(prp = aspaces_prp[get_cpunum()])) {
            prp = sysmgr_prp;
        }
    }
    if (!prp) {
        return 0;
    }

    r = memmgr.vaddrinfo(prp, vaddr, &paddr, &size, VI_KDEBUG);
    *paddrp = paddr;
    if (size < *sizep)
        *sizep = size;
    return r;
}

int (*kdebug_path_callout)(struct kdebug_entry * entry, char *buff, int buffsize);

int kd_request(union kd_request *r)
{
    unsigned i;

    switch (r->hdr.req) {
    case KDREQ_VADDRINFO:
        r->vaddrinfo.prot =
            kdebug_vtop(r->vaddrinfo.entry, r->vaddrinfo.vaddr,
                        &r->vaddrinfo.paddr, &r->vaddrinfo.size);
        break;
    case KDREQ_PATH:
        if (kdebug_path_callout != NULL) {
            r->path.len = kdebug_path_callout(r->path.entry, r->path.buff, r->path.len);
        } else {
            r->path.len = 0;
        }
        break;
    case KDREQ_PARKIT:
        {
            extern unsigned hart_ids[];
            for (int _hi = 0; _hi < num_processors; ++_hi) {
                unsigned h = hart_ids[_hi];
                if ((h != get_cpunum()) && alives[h]) {
                    SENDIPI(h, IPI_PARKIT);
                }
            }
        }
        break;
    case KDREQ_INVOKE:
        if (kdinvoke_hook != NULL) {
            return kdinvoke_hook(r);
        }
        // Fall through
    default:
        return ENOSYS;
    }
    return EOK;
}


static struct kdebug_info *register_info(void)
{
    struct kdebug_info *info;

    info = privateptr->kdebug_info;
    if (info == NULL) {
        info = _scalloc(sizeof *info);

        info->proc_version = KDEBUG_PROC_CURRENT;
        info->request = outside_kd_request;
        // We can get rid of outside_kdebug_path & vaddr_to_paddr2
        // after a while: 2008/04/24
        info->debug_path = outside_kdebug_path;
        info->vaddr_to_paddr2 = outside_vaddr_to_paddr;
        info->kdbg_private = &private;
        info->timestamp = timestamp;

        privateptr->kdebug_info = info;
    }
    return info;
}


void kdebug_init(int (*kdebug_path)(struct kdebug_entry * entry, char *buff, int buffsize))
{

    kdebug_path_callout = kdebug_path;
    (void) register_info();
}


//  LINK2_BEG(kdebug_info.resident_list, &prp->kdebug, struct kdebug_entry);
int kdebug_attach(struct kdebug_entry *entry, int resident)
{
    struct kdebug_info *info;
    struct kdebug_entry **head;

    info = register_info();

    if (!entry->prev) {
        head = resident ? &info->resident_list : &info->process_list;
        INTR_LOCK(&kdebug_slock);
        entry->prev = head;
        if ((entry->next = *head)) {
            entry->next->prev = &entry->next;
        }
        *head = entry;
        INTR_UNLOCK(&kdebug_slock);
    }
    info->flags |= KDEBUG_FLAG_DIRTY;
    return 0;
}


int kdebug_unlink(struct kdebug_entry *entry)
{
    INTR_LOCK(&kdebug_slock);
    if ((*entry->prev = entry->next)) {
        entry->next->prev = entry->prev;
    }
    entry->prev = 0;
    INTR_UNLOCK(&kdebug_slock);
    return 0;
}


static void do_kdebug_detach(void *data)
{
    struct kdebug_entry *entry = data;

    if (entry->flags & KDEBUG_FLAG_DEBUGGED) {
        struct kdebug_callback *call;

        entry->flags |= KDEBUG_FLAG_UNLOADED;
        register_info()->flags |= KDEBUG_FLAG_DIRTY;
        call = privateptr->kdebug_call;
        if ((call != NULL) && (call->update_plist != NULL)) {
            call->update_plist(entry);
        }
    }
}


int kdebug_detach(struct kdebug_entry *entry)
{
    __Ring0(do_kdebug_detach, entry);
    return 0;
}


int kdebug_watch_entry(struct kdebug_entry *entry, uintptr_t ip)
{
    struct kdebug_callback *call;

    call = privateptr->kdebug_call;
    if (call != NULL) {
        if (call->update_plist != NULL) {
            //NYI: pass in process pointer
            call->update_plist(NULL);
        }
        if (call->watch_entry(entry, ip) == -1) {
            (void) kdprintf("\nStarted process, main=0x%x\n", ip);
            DebugKDBreak();
        }
    }
    return 0;
}


void kdebug_kdump_private(const struct kdump_private *kdump)
{
    register_info()->kdump_private = kdump;
}
