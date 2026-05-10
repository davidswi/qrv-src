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


//
// The object allocator for the system. All kernel objects are a fixed
// size and allocated using this routine. There is a soul list for each
// type of object. We an object is released we place it back on the soul
// list where it can be quickly reused by the next allocation for this
// object type. This is much faster than calling malloc().
//
//
// If objects have a special alignement constraint, we allocate "align" extra,
// and return an aligned pointer as the object.
//

#define ALIGN_PTR(ptr, align) 		(void **)(((uintptr_t)(ptr) + (align)) & ~((uintptr_t)(align)-1))
#define SAVED_PTR(ptr)				(*(void **)((uintptr_t)ptr - sizeof(void *)))

void *rdecl object_alloc(tProcess * prp, tSoul * soulp)
{
    void **ptr;
    tLimits *lip;

#ifndef NDEBUG
    // We may be called one of three ways:
    //  1. a proc thread.
    //  2. a locked kernel.
    //  3. an unnested interrupt (uniprocessor only).
    {
        unsigned ik;

#if CONFIG_PROCESSORS_MAX > 1
        InterruptDisable();
        ik = get_inkernel();
        if ((ik & INKERNEL_NOW) && !(ik & INKERNEL_LOCK) && ((ik >> 24) == get_cpunum())) {
            crash();
        }
        if (alives[0]) {
            InterruptEnable();
        }
#else
        ik = get_inkernel();
        if ((ik != 0) && !(ik & INKERNEL_LOCK) && (ik != 1)) {
            crash();
        }
#endif
    }
#endif

    // Check to make sure prp has not exceeded its limits.
    if (prp && (lip = prp->limits)) {
        int type = soulp->type;

        if (lip->cur[type] >= lip->max[type] && (prp->flags & QRV_FLG_PROC_NO_LIMITS) == 0) {

            ///////////////////////////////////////////////////////
            ////////////////////  FIX_ME!!  ///////////////////////
            // For the moment, we comment the old "trace interface"
            // this old interface will be completely replaced
            // by the new one.
            //
            ///////////////////////////////////////////////////////

            return (NULL);
        }

        ++lip->cur[type];
    }

    if ((ptr = soulp->next) == NULL) {
        if ((ptr = object_grow(soulp)) == NULL) {
            return (ptr);
        }
    }

    soulp->next = *ptr;
    *ptr = NULL;

    // Track highwater
    if (soulp->highwater <= ++soulp->used)
        soulp->highwater = soulp->used;

    // Track highwater over 100 calls and make that our new min number
    // of objects to keep.
    if (++soulp->counter >= 100) {
        soulp->newmin = soulp->highwater;
        soulp->highwater = soulp->min;
        soulp->counter = 0;
    }
    if (soulp->align) {
        void **aligned_ptr;

        aligned_ptr = ALIGN_PTR(ptr, soulp->align);
        SAVED_PTR(aligned_ptr) = ptr;
#ifndef NDEBUG
        if ((uintptr_t) aligned_ptr & (soulp->align - 1))
            crash();
#endif
        return (aligned_ptr);
    } else {
        return (ptr);
    }
}


//
// Return an object back to its soul list.
//
void rdecl object_free(tProcess * prp, tSoul * soulp, void *ptr)
{
    tLimits *lip;

    // used to check to make sure we were in the kernel but now we
    // can't do that since proc may call these routines in its own
    // context

    if (soulp->align) {
        ptr = SAVED_PTR(ptr);
    }

    if (prp && (lip = prp->limits)) {
        if (--lip->cur[soulp->type] == ~0U) {
            crash();
        }
    }

    --soulp->used;
    if (!(soulp->flags & SOUL_NOFREE)) {
        // Do we have too many souls on this list?
        if ((soulp->total > soulp->newmin)) {
            // Yes. Free the soul back to the system.
            _sfree(ptr, soulp->size + soulp->align);
            --soulp->total;

            // Still more work to do.
            if (soulp->total > soulp->newmin)
                soul_compact = 1;   // This starts idle cleaning up.
            return;
        }
        // Was it a critical allocation?
        if (crit_sfree(ptr, soulp->size + soulp->align)) {
            --soulp->total;
            return;
        }
    }
    // Nope. Return this soul to the list.
    memset(ptr, 0, soulp->size + soulp->align);
    *(void **) ptr = soulp->next;
    soulp->next = ptr;
}


//
// Compact objects on a soul list if needed.
//
void rdecl object_compact(tSoul * soulp)
{
    void **ptr;

    // used to check to make sure we were in the kernel but now we
    // can't do that since proc may call these routines in its own
    // context

    if (soulp->total > soulp->newmin && (ptr = soulp->next)) {
        soulp->next = *ptr;
        _sfree(ptr, soulp->size + soulp->align);
        --soulp->total;

        if (soulp->total > soulp->newmin) {
            soul_compact = 1;   // More work to do.
        }
    }
}


//
// This grabs one or more new souls.
//
void *rdecl object_grow(tSoul * soulp)
{
    void **ptr;
    unsigned num;

    // used to check to make sure we were in the kernel but now we
    // can't do that since proc may call these routines in its own
    // context

    // If this is the first time grab the minimum requested.
    if (soulp->newmin == 0) {
        soulp->newmin = soulp->min;
#if 0
        if (soulp->type != -1) {
            if (vector_add(&soul_vector, soulp, soulp->type) != soulp->type)
                crash();
        } else {
            vector_add(&soul_vector, soulp, _QUERY_SOULS_NUM);
        }
#endif

        for (num = soulp->min; --num;) {
            (void) object_grow(soulp);
        }
    }

    if (soulp->flags & SOUL_CRITICAL)
        alloc_critical++;
    ptr = _scalloc(soulp->size + soulp->align);
    if (soulp->flags & SOUL_CRITICAL)
        alloc_critical--;

    if (ptr == NULL) {


        ///////////////////////////////////////////////////////
        ////////////////////  FIX_ME!!  ///////////////////////
        // For the moment, we comment the old "trace interface"
        // this old interface will be completely replaced
        // by the new one.
        //
        ///////////////////////////////////////////////////////

        return (NULL);
    }

    ++soulp->total;
    *ptr = soulp->next;
    soulp->next = ptr;

    return (soulp->next);
}



//
// Adjust the size of the soul entry to allow for more data
//
unsigned rdecl object_register_data(tSoul * soulp, size_t size)
{
    unsigned r;

    CRASHCHECK(soulp->next != NULL);

    r = (unsigned)ROUNDUP(soulp->size, sizeof(uint64_t));
    soulp->size = (uint32_t)(r + size);
    return (r);
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(object_alloc);
EXPORT_SYMBOL(object_free);
EXPORT_SYMBOL(object_register_data);
#endif
