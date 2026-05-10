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


//RUSH3: There are probably pieces of this code that can be pulled
//RUSH3: into support routines placed in the CPU-independent directory

int
pageman_map_xfer(tProcess * actprp, tProcess * prp, iov_t ** piov, int *pparts, int *poff, iov_t * pniov,
             int *pnparts, unsigned flags)
{
    unsigned base;
    uintptr_t last;
    iov_t *iov, *niov;
    unsigned parts, off, addr, size, nparts, nparts_max, bytes, bound, len;
    unsigned diff0, lo0, hi0, diff1, lo1, hi1;
    pxe_t *l1vaddr, *pl1, *pl1m;
    uintptr_t addr_map;
    struct xfer_slots *slot;
    tAddress *madp;
    unsigned pde_size = 1 << pd_bits;

#ifndef NDEBUG
    tAddress *adp;

    if (!prp || !(adp = prp->memory) || !(l1vaddr = adp->cpu.pgdir)) {
        return -1;
    }
#else
    l1vaddr = prp->memory->cpu.pgdir;
#endif

    // Get our cpu's slot structure
    slot = &xfer_slot[get_cpunum()];
    *((volatile uintptr_t *) &slot->base0) = 0;

    lo0 = lo1 = diff0 = diff1 = 0;
    // check and map iov_t address
    hi0 = 0;
    madp = actprp->memory;
    iov = (iov_t *) * piov;
    parts = *pparts;
    bound = prp->boundary_addr;
    if ((flags & MAPADDR_FLAGS_IOVKERNEL) == 0) {
#ifndef NDEBUG
        // boundary check
        last = (uintptr_t) iov + parts * sizeof(iov_t) - 1;
        if ((uintptr_t) iov > last
            || (!(flags & MAPADDR_FLAGS_SYSPRP) && !WITHIN_BOUNDARY((uintptr_t) iov, last, bound))) {
            return -1;
        }
#endif

        if ((uintptr_t) iov < CPU_USER_VADDR_END) {

            // usr address space
            // Find the next slot available
            base = slot->addr + (pde_size << 1);
            if (base >= slot->last) {
                base = slot->first;
            }

            *((volatile uintptr_t *) &slot->addr) = *((volatile uintptr_t *) &slot->base0) = base;

            pl1 = GENERIC_VTOPDIRP(l1vaddr, (uintptr_t) iov);
            if (madp) {
                pl1m = GENERIC_VTOPDIRP(madp->cpu.pgdir, (uintptr_t) base);
                if (pae_enabled) {
                    pl1m->pxe64 = pl1->pxe64 & ~(uint64_t) X86_PTE_USER;
                    pl1m = PXE_ADD(pl1m, sizeof(pl1m->pxe64));
                    pl1 = PXE_ADD(pl1, sizeof(pl1->pxe64));
                    pl1m->pxe64 = pl1->pxe64 & ~(uint64_t) X86_PTE_USER;
                } else {
                    pl1m->pxe32 = pl1->pxe32 & ~X86_PTE_USER;
                    pl1m = PXE_ADD(pl1m, sizeof(pl1m->pxe32));
                    pl1 = PXE_ADD(pl1, sizeof(pl1->pxe32));
                    pl1m->pxe32 = pl1->pxe32 & ~X86_PTE_USER;
                }
            } else {
                crash();
            }
            flushtlb();
            lo0 = (unsigned) iov & ~(pde_size - 1);
            hi0 = lo0 + (pde_size << 1);
            diff0 = base - lo0;
            iov = (void *) ((unsigned) iov + diff0);
            slot->prp = prp;
            *((volatile ptrdiff_t *) &slot->diff0) = diff0;
        }

    }
// check if the whole iov are all valid. If not, return error.
    addr = ((uintptr_t) iov) & ~(__PAGESIZE - 1);
    last = ((uintptr_t) (iov + (uint32_t) parts) - 1) & ~(__PAGESIZE - 1);
    if (addr > last) {
        return -1;
    }
    while (addr <= last) {
        if (xfer_memprobe((void *) addr) != 0) {
            return -1;
        }
        addr += __PAGESIZE;
    }

    // skip offsets
    off = *poff;
    while (off >= (len = GETIOVLEN(iov))) {
        if (--parts == 0) {     /* No more parts. */
            return 0;
        }
        off -= len;
        iov++;
    }
    addr = (unsigned) GETIOVBASE(iov) + off;
    size = len - off;

    // boundary check
    last = (uintptr_t) addr + size - 1;
    if (addr > last
        || (!(flags & MAPADDR_FLAGS_SYSPRP) && !WITHIN_BOUNDARY((uintptr_t) addr, last, bound))) {
        if (size != 0) {
            return -1;
        }
    }
    // mapping loop
    nparts = 1;
    niov = (iov_t *) pniov;
    nparts_max = *pnparts;
    bytes = 0;
    hi1 = 0;

    do {
        if ((uintptr_t) addr > CPU_USER_VADDR_END) {
            // system process and kernel address space
            len = size;
            addr_map = addr;
        } else {
            if ((addr < hi0) && (addr >= lo0)) {
                // within the first mapping area
                len = hi0 - addr;
                addr_map = addr + diff0;
            } else {
                if ((addr < hi1) && (addr >= lo1)) {
                    // within the second slot
                    len = hi1 - addr;
                    addr_map = addr + diff1;
                } else {
                    if (hi1 == 0) {
                        // we could allocate the second mapping area here
                        // Find the next slot available
                        base = slot->addr + (pde_size << 1);
                        if (base >= slot->last) {
                            base = slot->first;
                        }

                        *((volatile uintptr_t *) &slot->addr) = base;

                        pl1 = GENERIC_VTOPDIRP(l1vaddr, addr);
                        pl1m = GENERIC_VTOPDIRP(madp->cpu.pgdir, base);
                        if (pae_enabled) {
                            pl1m->pxe64 = pl1->pxe64 & ~(uint64_t) X86_PTE_USER;
                            pl1m = PXE_ADD(pl1m, sizeof(pl1m->pxe64));
                            pl1 = PXE_ADD((uintptr_t) pl1, sizeof(pl1->pxe64));
                            pl1m->pxe64 = pl1->pxe64 & ~(uint64_t) X86_PTE_USER;
                        } else {
                            pl1m->pxe32 = pl1->pxe32 & ~X86_PTE_USER;
                            pl1m = PXE_ADD(pl1m, sizeof(pl1m->pxe32));
                            pl1 = PXE_ADD((uintptr_t) pl1, sizeof(pl1->pxe32));
                            pl1m->pxe32 = pl1->pxe32 & ~X86_PTE_USER;
                        }
                        flushtlb();
                        slot->prp = prp;
                        lo1 = addr & ~(pde_size - 1);
                        hi1 = lo1 + (pde_size << 1);
                        diff1 = base - lo1;

                        slot->diff = diff1;

                        len = hi1 - addr;
                        addr_map = addr + diff1;
                    } else {
                        // no mapping space is available, return
                        break;
                    }
                }
            }
        }

        // mapped area is bigger?
        if (len >= size) {
            // one source iov is ended
            SETIOV(niov, addr_map, size);
            bytes += size;
            do {
                if (--parts == 0) {
                    // finish, no source iov left. reutrn home
                    *pnparts = nparts;
                    *pparts = parts;
                    return bytes;
                }
                iov++;
                addr = (unsigned) GETIOVBASE(iov);
                size = GETIOVLEN(iov);
            } while (size == 0);
            // boundary check
            last = (uintptr_t) addr + size - 1;
            if (addr > last
                || (!(flags & MAPADDR_FLAGS_SYSPRP)
                    && !WITHIN_BOUNDARY((uintptr_t) addr, last, bound))) {
                if (size != 0) {
                    return -1;
                }
            }
        } else {
            size -= len;
            bytes += len;
            addr += len;
            SETIOV(niov, addr_map, len);
        }

        niov++;
    } while (++nparts <= nparts_max);

    /* still have something left in src iov chain */
    *pnparts = --nparts;
    *pparts = parts;
    *poff = GETIOVLEN(iov) - size;
    if (((flags & MAPADDR_FLAGS_IOVKERNEL) == 0) && ((unsigned) iov >= MAP_BASE)
        && ((unsigned) iov < (MAP_BASE + MAP_SIZE))) {
        *piov = (void *) ((unsigned) iov - diff0);
    } else {
        *piov = iov;
    }

    return bytes;
}


