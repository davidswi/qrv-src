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

#include <unistd.h>
#include "externs.h"
#include <sys/mman.h>

/*
 * Boot heap allocated by startup via calloc_ram().
 * Defined in startup/main.c; excluded from sysram asinfo entries.
 */
extern paddr_t boot_heap_paddr;
extern size_t boot_heap_size;

void emm_init_mem(int phase)
{
    if (phase == 0) {
        /*
         * Seed the kernel heap with the boot heap region pre-allocated
         * by startup. This memory is NOT in sysram, so pa_init (which
         * runs later in taskman) won't try to manage it.
         */
        LOGF_D("emm_init_mem: boot_heap PA=%lx size=%lx\n",
               (unsigned long)boot_heap_paddr, (unsigned long)boot_heap_size);
        emm_pmem_add(boot_heap_paddr, boot_heap_size);
    }
}

static size_t _dummy_alloc(size_t size, void **addr)
{
    // Can't get anything more from the system, since it's all been
    // put in the heap.
    return 0;
}

int
emm_mmap(tProcess * prp, uintptr_t addr, size_t len, int prot, int flags,
         tPathMgrObject * obpe, uint64_t boff, size_t align, size_t preload, int fd,
         void **vaddr, size_t *size)
{
    uint64_t off = boff;

    // NYI: Doesn't handle PROT_NOCACHE
    // Physical can't do guardpages, so remove them from the len
    if (flags & MAP_STACK) {
        if (off >= len) {
            return EINVAL;
        }
        len -= off;
    }
    // Allocate memory
    if (flags & MAP_ANON) {
        len = (len + memmgr.pagesize - 1) & ~(memmgr.pagesize - 1);
        for (;;) {
            *vaddr = _sreallocfunc(0, 0, len, _dummy_alloc);
            if (*vaddr != NULL)
                break;
            if (!purger_invoke(len)) {
                return ENOMEM;
            }
        }
        *size = len;
        return EOK;
    }
    // since physical == virtual, return offset
    if ((flags & (MAP_PHYS | MAP_TYPE)) == (MAP_PHYS | MAP_SHARED)) {
        *vaddr = (void *) CPU_P2V(off);
        *size = len;
        return EOK;
    }

    return EINVAL;
}

int emm_munmap(tProcess * prp, uintptr_t addr, size_t len, int flags)
{
    MemobjDestroyed((void *) _syspage_ptr, CPU_V2P(addr), CPU_V2P(addr) + len - 1, 0, 0);
    _sfree((void *) addr, len);
    return EOK;
}

#define MEM_ALIGNMENT	(sizeof(uint64_t))
int emm_pmem_add(paddr_t start, paddr_t len)
{
    uintptr_t addr;
    uintptr_t end;

    // adjust to make sure addr and size fits within a page
    addr = ((uintptr_t) start + MEM_ALIGNMENT - 1) & ~(MEM_ALIGNMENT - 1);
    end = ((uintptr_t) (start + len) & ~(MEM_ALIGNMENT - 1));

    if ((end > addr) && (end != 0)) {
        _sfree((void *) CPU_P2V(addr), end - addr);
    }
    return EOK;
}

tPathMgrObject *emm_vaddr_to_memobj(tProcess * prp, void *vaddr, paddr_t *offset, int create)
{
    *offset = CPU_V2P(vaddr);
    return (void *) _syspage_ptr;
}
