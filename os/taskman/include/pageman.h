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

#ifndef _TASKMAN_PAGEMAN_H
#define _TASKMAN_PAGEMAN_H

#include "mm_internal.h"

//
// Page Manager (pageman) data structures
//

struct mm_map_head {
    struct mm_map *head;
    struct mm_map *rover;
    volatile unsigned lock;
    uintptr_t start;
    uintptr_t end;
    volatile unsigned walk_gen;
};

struct map_set {
    struct mm_map_head *head;
    struct mm_map *first;
    struct mm_map *last;
    struct mm_map *prev;
    int flags;
};

struct mm_object_ref {
    struct mm_object_ref *next;
    struct mm_aspace *adp;
    tPathMgrObject *obp;
    struct mm_map *first_ref;
    int fd;
};


#define EXTRA_FLAG_MADV_MASK	0x000f  // bottom 4 bits are POSIX_MADV_*
#define EXTRA_FLAG_RDONLY		0x0020
#define EXTRA_FLAG_LOADER		0x0040
#define EXTRA_FLAG_NOINHERIT	0x0080  // for minherit(), if we implement it
#define EXTRA_FLAG_SPECIAL		0x0100
#define EXTRA_FLAG_PRIMARY_STK	0x0200  // Can indicate with MAP_STACK & EXTRA_FLAG_LOADER if we need a bit
#define EXTRA_FLAG_CACHE_CLEANED 0x0400 // Only used with direct mappings
#define EXTRA_FLAG_GBL_VADDR	0x0800
#define EXTRA_FLAG_RLIMIT_DATA   0x1000 // include in rlimit accounting

struct mm_map {
    struct mm_map *next;
    struct mm_object_ref *obj_ref;
    off64_t offset;
    struct {
        struct mm_map *next;
        struct mm_map **owner;
    } ref;
    uintptr_t start;
    uintptr_t end;
    intptr_t reloc;
    unsigned mmap_flags;
    unsigned extra_flags;
    unsigned short last_page_bss;
    uint8_t spare;
    volatile uint8_t inuse;
//If things get added, there is code that needs to be modified...
//Grep for "MAPFIELDS:" to find the places.
};


#define MM_ASFLAG_PRIVATIZING           0x00000008

struct mm_aspace {
    struct mm_map_head map;
    struct {
        uintptr_t vmem;
        uintptr_t data;
        uintptr_t stack;
        uintptr_t memlock;
        uintptr_t rss;
    } rlimit;
    tPathMgrObject *anon;
    struct _memmgr_rwlock rwlock;
    struct process_entry *owner;
    unsigned fault_owner;
    unsigned flags;
    uintptr_t tmap_base;
    size_t tmap_size;
    struct cpu_mm_aspace cpu;
};


/*
 * NYI: sync object identification from physical address.
 * The old QNX code used 8 bits from the upper 32 bits of paddr, which
 * is insufficient for full 64-bit addressing. For now, use a single
 * global object (syspage). This will need a proper hash table later.
 */
#define PADDR_TO_SYNC_OBJ(addr)	((void *)_syspage_ptr)
#define PADDR_TO_SYNC_OFF(addr)	((paddr_t)(addr))


#ifndef CPU_ZERO_PAGE
#define CPU_ZERO_PAGE(d, l, mm)	memset((d), 0, (l))
#endif


#ifndef CPU_FAULT_ON_WRITE_WORKS
#define CPU_FAULT_ON_WRITE_WORKS	1
#endif

#ifndef	CPU_1TO1_FLUSH
#define	CPU_1TO1_FLUSH(v, l)
#endif

extern int cpu_pageman_mcreate(tProcess *);
extern void cpu_pageman_mdestroy(tProcess *);
extern int cpu_pageman_fault(struct fault_info *);
extern unsigned cpu_pageman_vaddrinfo(tProcess *, uintptr_t, paddr_t *, size_t *);


#define PTE_OP_MAP			0x0001
#define PTE_OP_PROT			0x0002
#define PTE_OP_UNMAP		0x0004
#define PTE_OP_PREALLOC		0x0008
#define PTE_OP_BAD			0x0010
#define PTE_OP_PREEMPT		0x0080
#define PTE_OP_MERGESTARTED	0x0100
#define PTE_OP_TEMP			0x0200
#define PTE_OP_FORCEMERGE	0x0400

struct mm_pte_manipulate {
    paddr_t paddr;
    tAddress *adp;
    uintptr_t start;
    uintptr_t end;
    uintptr_t split_end;
    uintptr_t first;
    unsigned prot;
    unsigned op;
    unsigned special;
    unsigned shmem_flags;
};

extern int cpu_pte_split(uintptr_t split, struct mm_pte_manipulate *);
extern int cpu_pte_manipulate(struct mm_pte_manipulate *);
extern int cpu_pte_merge(struct mm_pte_manipulate *);

int map_init(struct mm_map_head *, uintptr_t start, uintptr_t end);
int map_fini(struct mm_map_head *);
int map_create(struct map_set *, struct map_set *,
               struct mm_map_head *, uintptr_t va, uintptr_t size, uintptr_t mask, unsigned flags);
uintptr_t map_find_va(struct mm_map_head *, uintptr_t va, uintptr_t size,
                      uintptr_t mask, unsigned flags);
int map_split(struct map_set *, size_t);
int map_add(struct map_set *);
int map_remove(struct map_set *);
int map_coalese(struct map_set *);
int map_destroy(struct map_set *);
void map_set_update(struct map_set *, struct mm_map *, struct mm_map *);
int map_fault_lock(struct mm_map_head *);
void map_fault_unlock(struct mm_map_head *);

int rdecl rlimit_blown(tProcess *, int, size_t);

void sysaddr_map(void *);

#define MI_NONE			0x00
#define MI_SPLIT		0x01
#define MI_NEXT			0x02
#define MI_SKIP_SPECIAL	0x04

int map_isolate(struct map_set *, struct mm_map_head *, uintptr_t start, size_t size, int flags);

extern int pte_map(tAddress *, uintptr_t, uintptr_t, int, tPathMgrObject *, paddr_t, unsigned);
extern int pte_prot(tAddress *, uintptr_t, uintptr_t, unsigned, tPathMgrObject *);
extern int pte_unmap(tAddress *, uintptr_t, uintptr_t, tPathMgrObject *);
extern int pte_bad(tAddress *, uintptr_t);
extern int pte_prealloc(tAddress *, uintptr_t, uintptr_t);
extern int pte_temp_map(tAddress *, uintptr_t, struct pa_quantum *, struct mm_map *, size_t,
                        int (*func)(void *, size_t, void *), void *);

extern int memref_add(struct mm_map *, tPathMgrObject *, tAddress *, int fd);
extern void memref_del(struct mm_map *);
extern int memref_walk(tPathMgrObject *, int (*)(struct mm_object_ref *, struct mm_map *, void *), void *);
extern void memref_walk_restart(struct mm_map_head *);

extern off64_t anmem_offset(tPathMgrObject *, uintptr_t, size_t);
extern void anmem_unoffset(tPathMgrObject *, off64_t, size_t);

extern int memobj_pmem_del_len(tPathMgrObject *, off64_t, uint64_t);
extern int memobj_pmem_del_end(tPathMgrObject *, off64_t, off64_t);
extern int memobj_pmem_add(tPathMgrObject *, off64_t, size_t, int);
extern int memobj_pmem_add_pq(tPathMgrObject *, off64_t, struct pa_quantum *);
extern int memobj_pmem_split(tPathMgrObject * obp, struct pa_quantum *pq, unsigned);
extern int memobj_offset_check(tPathMgrObject *, off64_t, uint64_t);

#define MPW_HOLES	0x01
#define MPW_PHYS	0x02
#define MPW_SYSRAM	0x04

extern int memobj_pmem_walk(int, tPathMgrObject *, off64_t, off64_t,
                            int (*func)(tPathMgrObject *, off64_t, struct pa_quantum *, size_t, void *),
                            void *);
extern int memobj_pmem_walk_mm(int, struct mm_map *,
                               int (*func)(tPathMgrObject *, off64_t, struct pa_quantum *, size_t,
                                           void *), void *);

// These defines have to be different from all the user visible unmap flags
#define UNMAP_PRIVATIZE	0x80000000u
#define UNMAP_NORLIMIT	0x40000000u

extern int ms_unmap(tAddress *, struct map_set *, unsigned);
extern int mm_sync(tPathMgrObject *, struct mm_map *, int);

#define MR_NONE		0x0000
#define MR_WRITE	0x0001
#define MR_NOINIT	0x0002
//define unused     0x0004
#define MR_TRUNC	0x0008

extern int memory_reference(struct mm_map **, uintptr_t, uintptr_t, unsigned, struct map_set *);

extern void fault_init(void);


#if defined(CPU_GBL_VADDR_START)
extern void gbl_vaddr_init(void);
extern int gbl_vaddr_unmap(uintptr_t, size_t);

#define GBL_VADDR_INIT()		gbl_vaddr_init()
#define	GBL_VADDR_UNMAP(v, s)	gbl_vaddr_unmap((v), (s))

    //RUSH3: ARMism
extern int cpu_gbl_mmap(tAddress *, uintptr_t, uintptr_t, unsigned);
extern void cpu_gbl_unmap(tAddress *, uintptr_t, uintptr_t, unsigned);
#else
#define GBL_VADDR_INIT()
#define	GBL_VADDR_UNMAP(v, s)	ENOTSUP
#endif

#undef MMF
#define MMF(r, f, p, e)		MMF_PROTO(r, f, p, e)
MM_FUNCS(pageman)
extern int munmap_flags_default;
extern intrspin_t map_spin;
extern struct vaddr_range system_code_vaddr;
extern struct vaddr_range system_data_vaddr;
extern uintptr_t(*vaddr_search_adjust_hook) (uintptr_t vaddr,
                                             tAddress * adp, unsigned flags, uintptr_t size);

#define PMEM_STATS_FREE     0x0
#define PMEM_STATS_ALLOCATE 0x1

extern void (*pmem_stats_hook)(tPathMgrObject * obp, size_t size, unsigned type);


// We can save some time by not locking the anonymous object sometimes
// if there aren't multiple address spaces referencing it
// ("/proc/<pid>/as" mappings). However, there's a gotcha. With the
// debug version of procnto, the VERIFY_OBJ_LOCK() macros will start
// complaining that the object isn't locked. So, if we're building
// a debug version, we pretend that the anon object is always has
// multiple references, so it always gets locked and VERIFY_OBJ_LOCK()
// is happy
#ifdef NDEBUG
#define ANMEM_MULTI_REFS(obp)	((obp)->mem.mm.flags & MM_ANMEM_MULTI_REFS)
#else
#define ANMEM_MULTI_REFS(obp)	1
#endif

#endif /* _TASKMAN_PAGEMAN_H */
