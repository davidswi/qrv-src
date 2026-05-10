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
#include "pageman.h"

#include <sys/rsrcdbmgr.h>
#include <sys/rsrcdbmsg.h>


static kmutex_t rl_mux = KMUTEX_INITIALIZER;
static kmutex_t tymem_lock = KMUTEX_RMUTEX_INIT;

static int
match_name(struct asinfo_entry *base_as, struct asinfo_entry *as,
           const char *name, size_t name_len)
{
    const char *str = SYSPAGE_ENTRY(strings)->data;
    const char *curr;
    const char *p;
    size_t len;

    p = &name[name_len];
    for (;;) {
        if (p == name)
            break;
        if (p[-1] == '/')
            break;
        --p;
    }
    curr = &str[as->name];
    {
        size_t prefix = (size_t)(p - name);   // always >= 0: p starts at name+name_len, moves back
        len = name_len - prefix;
    }

    //Check that this piece matches
    if (strlen(curr) != len)
        return 0;
    if (memcmp(curr, p, len) != 0)
        return 0;

    //See if that was the whole given name
    if (p == name)
        return 1;

    // First character in given name is a "/" => must be top level asinfo.
    if ((p == &name[1]) && (as->owner == AS_NULL_OFF))
        return 1;

    //More to given name, no owner for current asinfo
    if (as->owner == AS_NULL_OFF)
        return 0;

    //See if prefix also matches.
    return match_name(base_as,
                      (struct asinfo_entry *) ((uint8_t *) base_as + as->owner),
                      name, (name_len - len) - 1);
}


static void kill_restrict(struct pa_restrict *par)
{
    struct pa_restrict *next;

    while (par != NULL) {
        next = par->next;
        _sfree(par, sizeof(*par));
        par = next;
    }
}


static int one_restrict_create(const char *name, size_t name_len, struct pa_restrict **rp)
{
    struct asinfo_entry *base_as = SYSPAGE_ENTRY(asinfo);
    struct asinfo_entry *as;
    struct asinfo_entry *try_as;
    unsigned num;
    struct pa_restrict *par;
    struct pa_restrict *new;
    struct pa_restrict **owner;
    struct pa_restrict *try;

    // We're hiding the asinfo pointer inside the checker field of the
    // restrict entry so we can remember both the priority & alloc_checker
    // field in this routine. It all gets fixed up at the end.

    as = base_as;
    par = NULL;
    num = _syspage_ptr->asinfo.entry_size / sizeof(*as);
    while (num != 0) {
        if (match_name(base_as, as, name, name_len)) {
            owner = &par;
            for (;;) {
                try = *owner;
                if (try == NULL)
                    break;
                try_as = (struct asinfo_entry *) try->checker;
                if (try_as->priority < as->priority)
                    break;
                owner = &try->next;
            }
            new = _smalloc(sizeof(*new));
            if (new == NULL) {
                kill_restrict(par);
                return ENOMEM;
            }
            new->start = as->start;
            new->end = as->end;
            new->checker = (void *) as;
            new->next = *owner;
            *owner = new;
        }
        ++as;
        --num;
    }
    if (par == NULL)
        return ENOENT;
    //RUSH3: coalese overlapping/adjacent entries where possible
    for (try = par; try != NULL; try = try->next) {
        try_as = (void *) try->checker;
        try->checker = try_as->alloc_checker;
    }
    *rp = par;
    return EOK;
}


static int multi_restrict_create(const char *name, tPathMgrObject * obp, memclass_attr_t * attr)
{
    int is_sysram;
    struct pa_restrict *try;
    struct pa_restrict *new;
    struct pa_restrict *par;
    struct pa_restrict **owner;
    struct pa_restrict *check1;
    struct pa_restrict *check2;
    const char *curr;
    char last_op;
    int r;

    obp->mem.mm.restriction = NULL;
    par = NULL;
    curr = name;
    last_op = ' ';
    do {
        switch (*curr) {
        case '\0':
        case '|':
        case '&':
            if (curr == name) {
                kill_restrict(par);
                return EINVAL;
            }
            {
                size_t nlen = (size_t)(curr - name);  // always >= 0: curr starts at name
                r = one_restrict_create(name, nlen, &new);
            }
            if (r != EOK) {
                kill_restrict(par);
                return r;
            }
            switch (last_op) {
            case ' ':
                // first time, just set par to new
                par = new;
                break;
            case '|':
                // unioning the two names together, just tack the new
                // restriction list to the end of the first
                owner = &par;
                for (;;) {
                    try = *owner;
                    if (try == NULL)
                        break;
                    owner = &try->next;
                }
                *owner = new;
                break;
            case '&':
                // want the intersection of the two restriction lists
                try = NULL;
                owner = &try;
                for (check1 = par; check1 != NULL; check1 = check1->next) {
                    // walk the second list and look for overlapping entries
                    for (check2 = new; check2 != NULL; check2 = check2->next) {
                        paddr_t start = ~(paddr_t) 0;
                        paddr_t end = (paddr_t) 0;

                        if ((check2->start >= check1->start) && (check2->end <= check1->end)) {
                            // 'check2' fully contined within 'check1'
                            start = check2->start;
                            end = check2->end;
                        } else if ((check1->start >= check2->start) && (check1->end <= check2->end)) {
                            // 'check1' fully contained within 'check2'
                            start = check1->start;
                            end = check1->end;
                        } else if ((check2->start < check1->start) && (check2->end > check1->start)) {
                            // start of 'check1' included in 'check2'
                            start = check1->start;
                            end = check2->end;
                        } else if ((check2->start < check1->end) && (check2->end > check1->end)) {
                            // end of 'check1' included in 'check2'
                            start = check2->start;
                            end = check1->end;
                        }
                        if (start < end) {
                            // found an overlap
                            struct pa_restrict *p;

                            p = _smalloc(sizeof(*p));
                            if (p == NULL) {
                                kill_restrict(par);
                                kill_restrict(new);
                                return ENOMEM;
                            }
                            p->next = NULL;
                            p->checker = check1->checker;
                            p->start = start;
                            p->end = end;
                            *owner = p;
                            owner = &p->next;
                        }
                    }
                }
                kill_restrict(par);
                kill_restrict(new);
                par = try;
                break;
            default:
                break;
            }
            last_op = *curr;
            name = curr + 1;
            break;
        default:
            break;
        }
        ++curr;
    } while (last_op != '\0');
    if (par == NULL) {
        // empty intersection....
        return ENODEV;
    }
    attr->size = 0;
    attr->limits.alloc.size.min = __PAGESIZE;   // FIX ME
    attr->limits.alloc.size.max = memsize_t_INFINITY;   // FIX ME
    is_sysram = 0;
    for (try = par; try != NULL; try = try->next) {
        // If any piece of the restriction list overlaps with a
        // system ram entry, we're only going to allocate out of the
        // system ram piece. If a POSIX_TYPED_MEM_MAP_ALLOCATABLE request
        // is used for that region, it's the user's lookout.
        is_sysram |= pa_sysram_overlap(try);
        //RUSH2: This is actually wrong since there can be overlapping
        //RUNS2: entries in the restriction list
        attr->size += (try->end - try->start) + 1;
    }
    if (!is_sysram)
        obp->mem.mm.flags |= MM_MEM_RDB;
    obp->mem.mm.restriction = par;
    return EOK;
}


int tymem_create(tPathMgrObject * obp, void *extra)
{
    return shmem_create(obp, extra);
}


int tymem_done(tPathMgrObject * obp)
{
    if (obp->mem.mm.refs != NULL)
        return 0;

    /* FIX ME - following required as per comments on per open() tPathMgrObject creation */
    if (obp->tymem.name != NULL) {
        _sfree(obp->tymem.name, strlen(obp->tymem.name + 1));
    }

    return 1;
}

/*
 * tymem_register
 *
 * this routine ties the memclass table to the resource database. Its main
 * purpose is to check for the existence of <name> and add it to the class table
 * with the startup defined attributes if it does exist.
 *
 * The default access functions will be used hence NULL is passed for the
 * access functions parameter
 *
 * On error, errno will be returned and the entry will not be added
 *
 * Should be reworked so that there is one memory class repository
*/
int tymem_register(const char *name)
{

    tPathMgrObject tmp_obj;
    memclass_attr_t attr;
    int r;

    r = multi_restrict_create(name, &tmp_obj, &attr);
    if (r != EOK)
        r = ENOENT;

/*
 * FIX ME
 * Currently what I am doing is using restrict_create() with a temporary tPathMgrObject
 * only to setup the 'attr' structure for the restriction since it knows
 * about sizes, etc. Then, I delete the restriction and the temporary tPathMgrObject.
 * When an open() on the memory class is done, I recreate the restriction so that
 * can have an tPathMgrObject per open() similar to a processes anonymous memory tPathMgrObject.
 * As a minimum, I should eliminate the restrict_create() call for every open since
 * it is wasteful. Not positve I even need the per open() tPathMgrObject. Could just account
 * the tPathMgrObject (and its name) to the system heap.
 *
*/
    kill_restrict(tmp_obj.mem.mm.restriction);
    return r;
}

//RUSH1: permission checking?
int memmgr_tymem_open(const char *name, int oflags, tPathMgrObject ** obpp, tProcess * prp)
{
    tPathMgrObject *obp;
    size_t name_len;
    int r;
    memclass_attr_t dummy_attr;

    mutex_lock(&rl_mux);
    r = ENOMEM;
    /*
     * although this tPathMgrObject will be created in order to represent a partition
     * of a different class of memory, the tPathMgrObject itself will be allocated from
     * the callers sysram memory partition
     */
    obp = object_create(OBJECT_MEM_TYPED, NULL, prp);
    if (obp == NULL)
        goto fail1;

    name_len = strlen(name) + 1;
    obp->tymem.name = _smalloc(name_len);
    if (obp->tymem.name == NULL) {
        goto fail2;
    }
    memcpy(obp->tymem.name, name, name_len);
    r = multi_restrict_create(name, obp, &dummy_attr);
    if (r != EOK)
        goto fail2;

    *obpp = obp;
    mutex_unlock(&rl_mux);
    return EOK;

  fail2:
    object_done(obp);

  fail1:
    mutex_unlock(&rl_mux);
    return r;
}


void memmgr_tymem_close(tPathMgrObject * obp)
{
    memobj_lock(obp);
    kill_restrict(obp->mem.mm.restriction);
    (void) shmem_done(obp);     // Free up pmem list if possible
    memobj_unlock(obp);
}


struct pa_quantum *tymem_rdb_alloc(tPathMgrObject * obp, size_t size, unsigned flags)
{
    rsrc_request_t req;
    int r;
    struct pa_quantum *head;
    struct pa_quantum **owner;
    struct pa_quantum *pq;
    size_t requested_size;
    struct pa_restrict *rl;
    memsize_t resv_size = 0;

    head = NULL;
    owner = &head;
    requested_size = size;

    /* this lock won't work if the kernel ever uses non sysram memory for any internal objects */
    CRASHCHECK(KerextAmInKernel());
    mutex_lock(&tymem_lock);

    do {
      restart:
        rl = obp->mem.mm.restriction;

        for (;;) {
            req.length = size;
            req.start = rl->start;
            req.end = rl->end;
            req.align = __PAGESIZE;
            req.flags = RSRCDBMGR_MEMORY | RSRCDBMGR_FLAG_RANGE | RSRCDBMGR_FLAG_ALIGN;

            /* can the allocator satisfy the request ? */
            if (mem_free_size < (size - resv_size)) {
                goto fail1;
            }
            if ((r = rsrcdbmgr_proc_interface(&req, 1, RSRCDBMGR_REQ_ATTACH)) == EOK) {
                pq = pa_alloc_fake(req.start, size);
                if (pq == NULL) {
                    mutex_unlock(&tymem_lock);
                    goto fail2;
                }
                pq->u.inuse.next = NULL;
                pq->flags |= PAQ_FLAG_RDB;
                *owner = pq;
                owner = &pq->u.inuse.next;
                break;
            }
            rl = rl->next;
            if (rl == NULL) {
                if (flags & PAA_FLAG_CONTIG)
                    goto fail1;
                if (size <= __PAGESIZE)
                    goto fail1;
                size >>= 1;
                goto restart;
            }
        }
        requested_size -= size;
    } while (requested_size != 0);

    mutex_unlock(&tymem_lock);
    return head;

  fail2:
    tymem_rdb_free(obp, req.start, size);

  fail1:
    while (head != NULL) {
        pq = head->u.inuse.next;
        tymem_rdb_free(obp, pa_quantum_to_paddr(head), NQUANTUM_TO_LEN(head->run));
        pa_free_fake(head);
        head = pq;
    }

    mutex_unlock(&tymem_lock);
    return NULL;
}


struct pa_quantum *tymem_rdb_alloc_given(tPathMgrObject * obp, paddr_t paddr, size_t size, int *rp)
{
    rsrc_request_t req;
    int r;
    struct pa_quantum *pq;

    req.length = size;
    req.start = paddr;
    req.end = paddr + size - 1;
    req.flags = RSRCDBMGR_MEMORY | RSRCDBMGR_FLAG_RANGE;
    r = rsrcdbmgr_proc_interface(&req, 1, RSRCDBMGR_REQ_ATTACH);
    if (r != EOK) {
        goto fail1;
    }
    r = ENOMEM;
    pq = pa_alloc_fake(paddr, size);
    if (pq == NULL)
        goto fail2;
    pq->flags |= PAQ_FLAG_RDB;
    return pq;

  fail2:
    tymem_rdb_free(obp, paddr, size);

  fail1:
    *rp = r;
    return NULL;
}


void tymem_rdb_free(tPathMgrObject * obp, paddr_t paddr, size_t size)
{
    rsrc_request_t req;

    //RUSH2: handle partial frees
    req.start = paddr;
    req.end = paddr + size - 1;
    req.length = size;
    req.flags = RSRCDBMGR_MEMORY;
    (void)rsrcdbmgr_proc_interface(&req, 1, RSRCDBMGR_REQ_DETACH);
}

static void tymem_rdb_free_info(struct pa_restrict *rlp, paddr_t * totalp, paddr_t * contigp)
{
    struct pa_restrict *rp;
    int num;
    int idx;
    int i;
    rsrc_alloc_t list[20];
    paddr_t start;
    paddr_t end;
    paddr_t total;
    paddr_t contig;

    total = 0;
    contig = 0;

    idx = 0;
    for (;;) {
        num = rsrcdbmgr_proc_query(list, NUM_ELTS(list), idx, RSRCDBMGR_MEMORY);
        if (num <= 0)
            break;
        idx += num;
        for (i = 0; i < num; ++i) {
            if (!(list[i].flags & RSRCDBMGR_FLAG_USED)) {
                for (rp = rlp; rp != NULL; rp = rp->next) {
                    //RUSH3: If the list is in ascending order, kick out early
                    //RUSH3: if list[i].end < rp->start
                    start = max(list[i].start, rp->start);
                    end = min(list[i].end, rp->end);
                    if (start < end) {
                        paddr_t size;

                        size = (end - start) + 1;
                        total += size;
                        if (size > contig)
                            contig = size;
                    }
                }
            }
        }
    }
    if (totalp != NULL)
        *totalp = total;
    if (contigp != NULL)
        *contigp = contig;
}


void tymem_free_info(tPathMgrObject * obp, paddr_t * total, paddr_t * contig)
{
    if (obp->mem.mm.flags & MM_MEM_RDB) {
        tymem_rdb_free_info(obp->mem.mm.restriction, total, contig);
    } else {
        //RUSH3: This doesn't work for a physical system - the pa_*
        //RUSH3: routines are only used by the virtual memmgr code.
        pa_free_info(obp->mem.mm.restriction, total, contig);
    }
}

size_t rdb_reserve(size_t size)
{
    return size;
}
