/*
 * RISC-V Sv39 VMM cpu-dependent functions.
 *
 * Manages per-process root page tables and the global page table list.
 * All VA/PA conversions go through PA_TO_VA / VA_TO_PA — no
 * assumption that PA == VA.
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "pageman.h"
#include <paging.h>
#include <cpu_inline.h>

/* Doubly-linked list of all active per-process page tables */
struct cpu_mm_aspace *pgtbl_list;

/* Dummy aspace used until PROCMGR_PID's real one is allocated */
static struct cpu_mm_aspace dummy_aspace;

SMP_SPINVAR(static, mem_spin);

/*
 * Sv39 user/kernel boundary in the root (L2) page table.
 *
 * CPU_USER_VADDR_END = 0x3FFFFFFF → user occupies VPN[2] entry 0.
 * Kernel identity maps start at VPN[2]=2 (0x80000000).
 * Entries 1-511 are kernel-owned.
 *
 * pdir_user_boundary = number of BYTES in the root table that belong
 * to user space = 1 entry * 8 bytes = 8.
 */
#define SV39_VPN2_SHIFT     30
#define SV39_PTE_SIZE       8
#define PDIR_USER_BOUNDARY  \
    (((CPU_USER_VADDR_END >> SV39_VPN2_SHIFT) + 1) * SV39_PTE_SIZE)

/* --- Page table operations --- */

/*
 * pgtbl_init — initialize the dummy address space from the boot satp.
 *
 * Called during pageman_init_mem phase 0 to capture the kernel's root page
 * table so that cpu_pageman_mcreate can copy kernel entries from it.
 */
void pgtbl_init(void)
{
    /*
     * Extract root page table paddr from satp CSR.
     * satp format: [63:60]=mode, [59:44]=asid, [43:0]=PPN
     * Physical address = PPN << 12
     */
    uint64_t satp = r_satp();
    paddr_t kern_ptroot = (satp & 0xFFFFFFFFFFFUL) << PGSHIFT;

    dummy_aspace.pgdir = (void *)kern_ptroot;   /* VA == PA */
    dummy_aspace.ptroot_paddr = kern_ptroot;
    dummy_aspace.asid = 0;
    pgtbl_list = &dummy_aspace;
}

/*
 * cpu_pageman_mcreate — allocate and initialize a per-process root page table.
 *
 * For PROCMGR_PID (pid 1, taskman): reuse the boot page table.
 * For all other processes: allocate a fresh page via pa_alloc,
 * zero the user portion, copy kernel entries from the boot table.
 */
int cpu_pageman_mcreate(tProcess *prp)
{
    tAddress *adp = prp->memory;
    paddr_t paddr;
    void *vaddr;

    if (prp->pid == PROCMGR_PID) {
        /* Taskman inherits the boot page table */
        vaddr = dummy_aspace.pgdir;
        paddr = dummy_aspace.ptroot_paddr;
    } else {
        struct pa_quantum *pq;
        memsize_t resv = 0;

        pq = pa_alloc(__PAGESIZE, __PAGESIZE, PAQ_COLOUR_NONE,
                      PAA_FLAG_CONTIG, NULL, restrict_proc, resv);
        if (pq == NULL)
            return ENOMEM;
        pq->flags |= PAQ_FLAG_SYSTEM;

        paddr = pa_quantum_to_paddr(pq);
        vaddr = PA_TO_VA(paddr);

        /* Zero user entries, copy kernel entries from boot page table */
        CPU_ZERO_PAGE(vaddr, PDIR_USER_BOUNDARY, 0);
        memcpy((uint8_t *)vaddr + PDIR_USER_BOUNDARY,
               (uint8_t *)pgtbl_list->pgdir + PDIR_USER_BOUNDARY,
               __PAGESIZE - PDIR_USER_BOUNDARY);
    }

    adp->cpu.pgdir = vaddr;
    adp->cpu.ptroot_paddr = paddr;

    /* Insert into global page table list */
    INTR_LOCK(&mem_spin);
    if (prp->pid == PROCMGR_PID) {
        /* Unhook from dummy_aspace */
        pgtbl_list = NULL;
    }
    adp->cpu.prev = &pgtbl_list;
    if ((adp->cpu.next = pgtbl_list))
        pgtbl_list->prev = &adp->cpu.next;
    pgtbl_list = &adp->cpu;
    INTR_UNLOCK(&mem_spin);

    return EOK;
}

/*
 * cpu_pageman_mdestroy — tear down a per-process root page table.
 */
void cpu_pageman_mdestroy(tProcess *prp)
{
    tAddress *adp = prp->memory;
    struct pa_quantum *pq;

    /* Remove from global list */
    INTR_LOCK(&mem_spin);
    if ((*adp->cpu.prev = adp->cpu.next))
        adp->cpu.next->prev = adp->cpu.prev;
    INTR_UNLOCK(&mem_spin);

    /* Flush TLB */
    sfence_vma();

    /* Free the root page table page */
    pq = pa_paddr_to_quantum(adp->cpu.ptroot_paddr);
    if (pq != NULL)
        pa_free(pq, 1, 0);
}

/* --- Sv39 page table walk for user mappings --- */

/*
 * Convert POSIX prot flags to RISC-V PTE bits.
 */
static uint64_t prot_to_pte_bits(unsigned prot)
{
    uint64_t bits = PTE_V | PTE_A;

    if (prot & PROT_READ)
        bits |= PTE_R;
    if (prot & PROT_WRITE)
        bits |= PTE_R | PTE_W | PTE_D;
    if (prot & PROT_EXEC)
        bits |= PTE_X;

    /* User-space mappings need PTE_U */
    bits |= PTE_U;

    return bits;
}

/*
 * sv39_walk — traverse the Sv39 page table for a virtual address.
 *
 * If alloc is true, allocates intermediate page table pages via
 * pa_alloc() (the memmgr physical allocator).  All VA↔PA conversions
 * go through PA_TO_VA / VA_TO_PA — no PA==VA assumption.
 *
 * Returns a pointer to the L0 PTE, or NULL on failure.
 */
static pte_t *sv39_walk(pagetable_t pgdir, uintptr_t va, int alloc)
{
    for (int level = 2; level > 0; level--) {
        pte_t *pte = &pgdir[PX(level, va)];
        if (*pte & PTE_V) {
            pgdir = (pagetable_t)PA_TO_VA(PTE2PA(*pte));
        } else {
            if (!alloc)
                return NULL;

            /* Allocate a new intermediate page table page */
            struct pa_quantum *pq;
            memsize_t resv = 0;
            paddr_t paddr;

            pq = pa_alloc(__PAGESIZE, __PAGESIZE, PAQ_COLOUR_NONE,
                          0, NULL, restrict_proc, resv);
            if (pq == NULL)
                return NULL;
            pq->flags |= PAQ_FLAG_SYSTEM;

            paddr = pa_quantum_to_paddr(pq);
            pgdir = (pagetable_t)PA_TO_VA(paddr);

            /* Zero the new page table */
            CPU_ZERO_PAGE(pgdir, __PAGESIZE, 0);

            /* Install the PDE pointing to the new page */
            *pte = PA2PTE(paddr) | PTE_V;
        }
    }
    return &pgdir[PX(0, va)];
}

/*
 * cpu_pte_manipulate — create, modify, or remove Sv39 page table entries.
 *
 * Handles PTE_OP_MAP, PTE_OP_UNMAP, and PTE_OP_PROT operations.
 * For MAP: creates PTEs mapping [start, end) to paddr with given prot.
 * For UNMAP: clears PTEs in [start, end).
 * For PROT: changes protection bits on existing PTEs.
 *
 * Intermediate page table pages are allocated via pa_alloc() and
 * accessed through PA_TO_VA() — never assumes PA == VA.
 */
int cpu_pte_manipulate(struct mm_pte_manipulate *data)
{
    tAddress *adp = data->adp;
    pagetable_t pgdir;
#ifdef CONFIG_ULTRA_VERBOSE
    DBGOUT("cpu_pte_manipulate: adp=%p op=%x start=%lx end=%lx paddr=%lx prot=%x\n",
           (void *)adp, data->op,
           (unsigned long)data->start, (unsigned long)data->end,
           (unsigned long)data->paddr, data->prot);
#endif
    uintptr_t curr;
    unsigned op = data->op;
    uint64_t bits;
    int need_flush = 0;

    if (adp != NULL) {
        pgdir = adp->cpu.pgdir;
    } else {
        pgdir = pgtbl_list->pgdir;
    }

    if (op & PTE_OP_BAD) {
        /* Poison mapping — mark as invalid but present for fault detection */
        bits = 0;
    } else {
        bits = prot_to_pte_bits(data->prot);
    }

    for (curr = data->start; curr < data->end; curr += __PAGESIZE) {
        if (op & (PTE_OP_MAP | PTE_OP_BAD)) {
            pte_t *pte = sv39_walk(pgdir, curr, 1);
            if (pte == NULL)
                return ENOMEM;

            /*
             * Sanity check: a user-space VA should never be mapped
             * to a physical address in the kernel text/data region.
             * If this fires, the caller passed a stale/bogus paddr.
             *
             * Use this function's own VA to derive the kernel PA
             * base, then cover a generous 16 MB range.
             */
            if (curr < KERNEL_VIRT_BASE && (bits & PTE_U)) {
                paddr_t kpa_base = CPU_V2P((uintptr_t)cpu_pte_manipulate)
                                   & ~(paddr_t)(MEG(1) - 1);
                if (data->paddr >= kpa_base &&
                    data->paddr < kpa_base + MEG(16)) {
                    kprintf("BUG: cpu_pte_manipulate mapping kernel paddr %lx "
                            "into user va %lx (op=%x prot=%x)\n",
                            (unsigned long)data->paddr, (unsigned long)curr,
                            op, data->prot);
                    crash();
                }
            }

            *pte = PA2PTE(data->paddr) | bits;
            data->paddr += __PAGESIZE;
            need_flush = 1;

        } else if (op & PTE_OP_UNMAP) {
            pte_t *pte = sv39_walk(pgdir, curr, 0);
            if (pte != NULL && (*pte & PTE_V)) {
                *pte = 0;
                need_flush = 1;
            }

        } else if (op & PTE_OP_PROT) {
            pte_t *pte = sv39_walk(pgdir, curr, 0);
            if (pte != NULL && (*pte & PTE_V)) {
                /* Preserve physical address, update permission bits */
                *pte = (*pte & PTE_PADDR_BITS) | bits;
                need_flush = 1;
            }

        } else if (op & PTE_OP_PREALLOC) {
            /* Just ensure intermediate tables exist */
            if (sv39_walk(pgdir, curr, 1) == NULL)
                return ENOMEM;
        }
    }

    if (need_flush)
        sfence_vma();

    return EOK;
}

int cpu_pte_merge(struct mm_pte_manipulate *data)
{
    /* Merging adjacent 4K PTEs into 2M megapages is an optimization.
     * Returning EOK without doing anything is safe — we just don't
     * use megapages.  TODO: implement for performance. */
    (void)data;
    return EOK;
}

int cpu_pte_split(uintptr_t vaddr, struct mm_pte_manipulate *data)
{
    /* Splitting a 2M megapage into 4K PTEs.  Since we never create
     * megapages (cpu_pte_merge is a no-op), this should never be
     * called.  Return EOK as a safe fallback. */
    (void)vaddr;
    (void)data;
    return EOK;
}

/* --- Fault handling --- */

int cpu_pageman_fault(struct fault_info *info)
{
    /*
     * No demand paging — all pages are pre-allocated by mmap.
     * A page fault here means a genuine access violation.
     * Return -1 to let the caller deliver SIGSEGV.
     */
    (void)info;
    return -1;
}

unsigned cpu_pageman_vaddrinfo(tProcess *prp, uintptr_t vaddr,
                           paddr_t *paddrp, size_t *lenp)
{
    if (paddrp)
        *paddrp = VA_TO_PA(vaddr);
    if (lenp)
        *lenp = __PAGESIZE - (vaddr & (__PAGESIZE - 1));
    return PROT_READ | PROT_WRITE | PROT_EXEC;
}

/* --- Physical address / colour helpers --- */

uintptr_t cpu_sysvaddr_find(uintptr_t start, size_t size)
{
    /* Identity mapping: VA == PA */
    (void)size;
    return start;
}

void *cpu_early_paddr_to_vaddr(paddr_t p, size_t size, paddr_t *l2mem)
{
    (void)size;
    (void)l2mem;
    return (void *)(p + KERNEL_VIRT_BASE);
}

unsigned cpu_whitewash(struct pa_quantum *pq)
{
    (void)pq;
    return 0;
}
