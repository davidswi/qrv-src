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
#include "pathmgr_node.h"
#include "pathmgr_object.h"
#include "pathmgr_proto.h"

#include <sys/pathmgr.h>


/*
 * Mark flags for quicker searching later
 */
static void object_set_flags(tNode * nop, tPathMgrObject * obp)
{
    switch (obp->hdr.type) {
    case OBJECT_SERVER:
        if (!(obp->hdr.flags & PATHMGR_FLAG_DIR)) {
            nop->flags |= NODE_FLAG_NOCHILD;
        }
        break;
    case OBJECT_PROC_SYMLINK:
        nop->flags |= NODE_FLAG_NONSERVER;
        break;
    default:
        nop->flags |= NODE_FLAG_NONSERVER | NODE_FLAG_NOCHILD;
        break;
    }
}


/*
 * Allocate node entry if necessary, then link object to it.
 * The first objects marked BEFORE of AFTER will win out over
 * later objects marked the same way. If no position reqested
 * the object will be before other objects not marked as BEFORE.
 * The child_count field will be incremented on all ancestors to
 * allow the scaning routine to stop early when checking for
 * objects.
 */
tPathMgrObject *pathmgr_object_attach(tProcess * prp, tNode * nop, const char *path, int type, unsigned flags,
                              void *data)
{
    tPathMgrObject *obp, *p, **pp;

    /* Create the node in the pathname space */
    if (!(nop = pathmgr_node_lookup(nop, path, PATHMGR_LOOKUP_ATTACH | PATHMGR_LOOKUP_CREATE, 0))) {
        return 0;
    } else {
        /* Allocate the object */
        if (!(obp = object_create(type, data, prp))) {
            pathmgr_node_detach(nop);
            return 0;
        }
    }
    CRASHCHECK(obp->hdr.node || obp->hdr.len < sizeof obp->hdr);
    obp->hdr.flags = (_Uint16t)flags;

    /* Grab a mutex */
    mutex_lock(&pathmgr_mutex);

    /* Find requested location and link object to node */
    pp = &nop->object;

    if (obp->hdr.type != OBJECT_PROC_SYMLINK) {
        for (; (p = *pp); pp = &p->hdr.next) {
            /* PROC SYMLINKS come before everything */
            if (p->hdr.type == OBJECT_PROC_SYMLINK) {
                continue;
            }

            /* Skip after all object marked BEFORE */
            if (!(p->hdr.flags & PATHMGR_FLAG_BEFORE)) {

                /* If it wasn't requested to be AFTER link here */
                if (!(obp->hdr.flags & PATHMGR_FLAG_AFTER)) {
                    break;
                }

                /* Always go before an object marked AFTER */
                if (p->hdr.flags & PATHMGR_FLAG_AFTER) {
                    break;
                }
            }
        }
    }

    /* Link it to the node */
    obp->hdr.node = nop;
    obp->hdr.next = *pp;
    *pp = obp;
    // Set reference count to two - one for the pointer that
    // we're storing in the node, and one for the pointer that
    // the function is returning.
    obp->hdr.refs = 2;

    /* Mark flags for quicker searching later */
    object_set_flags(nop, obp);

    /* Increment child_object count in all ancesters */
    while (nop->parent != nop && (nop = nop->parent)) {
        nop->child_objects++;
    }

    /* Free the mutex */
    mutex_unlock(&pathmgr_mutex);

    return obp;
}


/*
 * This will remove an object from its neighbouring objects, then
 * unlink from the node. The object must be freed by the calling
 * routine after the unlink.
 */
void pathmgr_object_detach(tPathMgrObject * obp)
{
    tPathMgrObject *p, **pp;
    tNode *nop, *anc;
#ifndef NDEBUG
    int found = 0;
#endif

    /* Grab a mutex */
    mutex_lock(&pathmgr_mutex);

    nop = obp->hdr.node;
    obp->hdr.node = NULL;

    /* Unset these flags, they will be reset in the loop below */
    nop->flags &= (uint16_t)~(NODE_FLAG_NONSERVER | NODE_FLAG_NOCHILD);

    /* Scan the objects to remove this one */
    for (pp = &nop->object; (p = *pp); pp = &p->hdr.next) {
        if (p == obp) {
#ifndef NDEBUG
            found = 1;
#endif
            if (!(p = *pp = p->hdr.next)) {
                break;
            }
        }
        /* Mark flags for quicker searching later */
        object_set_flags(nop, p);
    }
#ifndef NDEBUG
    if (!found)
        crash();
#endif

    /* Decrement child_object count on all ancestors */
    anc = nop;
    while (anc->parent != anc && (anc = anc->parent)) {
        CRASHCHECK(anc->child_objects == 0);
        anc->child_objects--;
    }

    /* Free the mutex */
    mutex_unlock(&pathmgr_mutex);

    /* Now release the node */
    pathmgr_node_detach(nop);

    /* Detach the object */
    pathmgr_object_done(obp);
}


size_t pathmgr_object_pathname(tPathMgrObject * obp, size_t max, char *dest)
{
    int raw_len;

    mutex_lock(&pathmgr_mutex);
    if (obp->hdr.node != NULL) {
        raw_len = pathmgr_node2fullpath(obp->hdr.node, dest, (int)max);
        if (raw_len < 0) {
            raw_len = 0;
        }
    } else {
        raw_len = 0;
    }
    mutex_unlock(&pathmgr_mutex);
    return (size_t)raw_len;
}


tPathMgrObject *pathmgr_object_clone(tPathMgrObject * obp)
{
    atomic_add(&obp->hdr.refs, 1);
    return obp;
}


void pathmgr_object_unclone(tPathMgrObject * obp)
{
    atomic_sub(&obp->hdr.refs, 1);
}


void pathmgr_object_done(tPathMgrObject * obp)
{
    if (atomic_sub_value(&obp->hdr.refs, 1) == 1) {
        object_done(obp);
    }
}


static int dummy_done(tPathMgrObject * o)
{
    return 1;
}

static size_t dummy_name(tPathMgrObject * o, size_t max, char *dst)
{

    if (dst)
        dst[0] = '\0';
    return 0;
}

static int dummy_devctl(resmgr_context_t * ctp, io_devctl_t * msg, tPathMgrObject * obp)
{
    return ENOSYS;
}

extern int server_create(tPathMgrObject *, void *);
extern int symlink_create(tPathMgrObject *, void *);
extern int anmem_create(tPathMgrObject *, void *);
extern int anmem_done(tPathMgrObject *);
extern size_t anmem_name(tPathMgrObject *, size_t, char *);
extern int shmem_create(tPathMgrObject *, void *);
extern int shmem_done(tPathMgrObject *);
extern size_t shmem_name(tPathMgrObject *, size_t, char *);
extern int shmem_devctl(resmgr_context_t * ctp, io_devctl_t * msg, tPathMgrObject * obp);
extern int fdmem_create(tPathMgrObject *, void *);
extern int fdmem_done(tPathMgrObject *);
extern size_t fdmem_name(tPathMgrObject *, size_t, char *);
extern int tymem_create(tPathMgrObject *, void *);
extern int tymem_done(tPathMgrObject *);

struct object_info {
    unsigned len;
    int (*create)(tPathMgrObject *, void *);
    int (*done)(tPathMgrObject *);
    size_t (*name)(tPathMgrObject *, size_t, char *);
    int (*devctl)(resmgr_context_t * ctp, io_devctl_t * msg, tPathMgrObject * obp);
};

struct object_info obj_info[] = {
    //DEAD
    { 0 },
    //SERVER
    { sizeof(struct server_object), server_create, dummy_done, dummy_name, dummy_devctl },
    //NAME
    { sizeof(struct server_object), server_create, dummy_done, dummy_name, dummy_devctl },
    //PROC_SYMLINK
    { 0, symlink_create, dummy_done, dummy_name, dummy_devctl },
    //MEM_ANON
    { sizeof(struct mm_object_anon), anmem_create, anmem_done, anmem_name, dummy_devctl },
    //MEM_SHARED
    { sizeof(struct mm_object_shared), shmem_create, shmem_done, shmem_name, shmem_devctl },
    //MEM_FD
    { sizeof(struct mm_object_fd), fdmem_create, fdmem_done, fdmem_name, dummy_devctl },
    //MEM_TYPED
    { sizeof(struct mm_object_typed), tymem_create, tymem_done, dummy_name, dummy_devctl },
};


tPathMgrObject *object_create(int type, void *extra, tProcess * prp)
{
    struct object_info *info;
    unsigned len;
    tPathMgrObject *obp;

    info = &obj_info[type];
    len = info->len;
    if (len == 0) {
        int create_len = info->create(NULL, extra);
        if (create_len < 0)
            return NULL;
        len = (unsigned)create_len;
        if (len > PATHMGR_MAX_OBJECT_LEN) {
            //too big to fit into hdr.len. We can simply return because nothing was alloced since
            //we passed NULL for obp
            return NULL;
        }
    }
    obp = _scalloc(len);
    if (obp != NULL) {
        obp->hdr.type = (_Uint8t)type;
        CRASHCHECK(len > PATHMGR_MAX_OBJECT_LEN);
        obp->hdr.len = (_Uint8t) len;
        obp->hdr.creator = prp ? prp->pid : 0;

        if (info->create(obp, extra) != EOK) {
            _sfree(obp, obp->hdr.len);
            obp = NULL;
        }
    }
    return obp;
}

#define OBJECT_DONE_INPROGRESS	0x80000000

int object_done(tPathMgrObject * obp)
{
    int r = 0;

    if (obp->hdr.refs == 0) {
        atomic_set(&obp->hdr.refs, OBJECT_DONE_INPROGRESS);
        r = obj_info[obp->hdr.type].done(obp);
        atomic_clr(&obp->hdr.refs, OBJECT_DONE_INPROGRESS);
        if (r) {
            _sfree(obp, obp->hdr.len);
        }
    }
    return r;
}


size_t object_name(tPathMgrObject * obp, size_t max, char *name)
{
    return obj_info[obp->hdr.type].name(obp, max, name);
}


int object_devctl(resmgr_context_t * ctp, io_devctl_t * msg, tPathMgrObject * obp)
{
    return obj_info[obp->hdr.type].devctl(ctp, msg, obp);
}
