/*
 * RISC-V pageman_map_xfer -- cross-address-space iov remapping.
 *
 * When the kernel needs to copy message data between two processes
 * (xfermsg), the destination or source IOVs may contain user VAs
 * that belong to a *different* address space than the one currently
 * loaded in satp.  This function translates those user VAs to
 * kernel-accessible VAs by walking the target process's Sv39 page
 * table and converting PA -> kernel direct-map VA.
 *
 * License: Apache 2.0 + QNX QCL 2.0
 */

#include "pageman.h"

/*
 * sv39_va_to_pa -- walk a 3-level Sv39 page table (read-only) and
 * return the physical address + remaining contiguous bytes in the
 * mapping.  Returns (paddr_t)-1 on failure.
 */
static paddr_t sv39_va_to_pa(pagetable_t pgdir, uintptr_t va,
                              size_t *contig)
{
    for (int level = 2; level > 0; level--) {
        pte_t pte = pgdir[PX(level, va)];
        if (!(pte & PTE_V))
            return (paddr_t)-1;
        /* Check for superpage (R|W|X set on non-leaf level) */
        if (pte & (PTE_R | PTE_W | PTE_X)) {
            size_t pgsize = 1UL << PXSHIFT(level);
            paddr_t pa = PTE2PA(pte) | (va & (pgsize - 1));
            if (contig)
                *contig = pgsize - (va & (pgsize - 1));
            return pa;
        }
        pgdir = (pagetable_t)PA_TO_VA(PTE2PA(pte));
    }

    /* Level 0 -- leaf PTE */
    pte_t pte = pgdir[PX(0, va)];
    if (!(pte & PTE_V))
        return (paddr_t)-1;

    paddr_t pa = PTE2PA(pte) | (va & (PGSIZE - 1));
    if (contig)
        *contig = PGSIZE - (va & (PGSIZE - 1));
    return pa;
}

int pageman_map_xfer(tProcess *actprp, tProcess *prp,
                     iov_t **piov, int *pparts, int *poff,
                     iov_t *niov, int *pnparts, unsigned flags)
{
    tAddress *adp;
    pagetable_t pgdir;
    iov_t *iov;
    int parts, nparts, nparts_max, iov_advances, bytes;
    size_t off;
    uintptr_t bound;

    if (!prp || !(adp = prp->memory))
        return -1;
    pgdir = (pagetable_t)PA_TO_VA(adp->cpu.ptroot_paddr);

    iov = *piov;
    parts = *pparts;
    bound = prp->boundary_addr;
    nparts_max = *pnparts;
    iov_advances = 0;

    /*
     * The IOV list itself might be in the other process's user space.
     * Translate the IOV pointer so we can read the entries.
     */
    if (!(flags & MAPADDR_FLAGS_IOVKERNEL) &&
        (uintptr_t)iov < CPU_USER_VADDR_END) {
        paddr_t iov_pa = sv39_va_to_pa(pgdir, (uintptr_t)iov, NULL);
        if (iov_pa == (paddr_t)-1)
            return -1;
        iov = (iov_t *)PA_TO_VA(iov_pa);
    }

    /* Skip over the initial offset */
    off = (size_t)*poff;
    while (off >= GETIOVLEN(iov)) {
        size_t len = GETIOVLEN(iov);
        if (--parts == 0)
            return 0;
        off -= len;
        iov++;
        iov_advances++;
    }

    uintptr_t addr = (uintptr_t)GETIOVBASE(iov) + off;
    size_t size = GETIOVLEN(iov) - off;

    /* Boundary check */
    if (size != 0) {
        uintptr_t last = addr + size - 1;
        if (addr > last ||
            (!(flags & MAPADDR_FLAGS_SYSPRP) &&
             !WITHIN_BOUNDARY(addr, last, bound)))
            return -1;
    }

    nparts = 0;
    bytes = 0;

    while (nparts < nparts_max) {
        if (size == 0) {
            if (--parts <= 0)
                break;
            iov++;
            iov_advances++;
            addr = (uintptr_t)GETIOVBASE(iov);
            size = GETIOVLEN(iov);
            if (size == 0)
                continue;
            uintptr_t last = addr + size - 1;
            if (addr > last ||
                (!(flags & MAPADDR_FLAGS_SYSPRP) &&
                 !WITHIN_BOUNDARY(addr, last, bound)))
                return -1;
        }

        /* Addresses in kernel direct-map need no translation */
        if (addr >= KERNEL_VIRT_BASE) {
            size_t chunk = size;
            SETIOV(&niov[nparts], (void *)addr, chunk);
            nparts++;
            bytes += (int)chunk;
            addr += chunk;
            size -= chunk;
            continue;
        }

        /* Walk the target process's Sv39 page table */
        size_t contig = 0;
        paddr_t pa = sv39_va_to_pa(pgdir, addr, &contig);
        if (pa == (paddr_t)-1)
            return -1;

        /* Limit to what's contiguous in this mapping */
        size_t chunk = (contig < size) ? contig : size;

        SETIOV(&niov[nparts], PA_TO_VA(pa), chunk);
        nparts++;
        bytes += (int)chunk;
        addr += chunk;
        size -= chunk;
    }

    *pnparts = nparts;
    *pparts = parts;
    *poff = (int)(GETIOVLEN(iov) - size);

    /* Update the caller's IOV pointer using the original user VA */
    *piov = *piov + iov_advances;

    return bytes;
}
