/*
 * modpkg_elf.c — ELF64 parsing for CPIO modpkg modules
 *
 * Parses ELF64 binaries from the CPIO archive.
 * PT_LOAD segments are mapped into the user process's Sv39 address
 * space.  Writable segments (.data, .bss) are copied to freshly
 * allocated memory so the CPIO original stays intact.
 *
 * License: Apache 2.0
 */

#include "externs.h"
#include <sys/elf.h>
#include <elf/elf_dyn.h>
#include <cpu_elf.h>
#include <sys/cpio.h>
#include <paging.h>
#include <cpu_pgtable.h>
#include "modpkg_elf.h"

/* Load address for ld-qrv.so (matches ET_DYN_LOAD_ADDR in rtld machine/elf.h) */
#define RTLD_LOAD_BASE  0x100000UL


struct modpkg_module modpkg_modules[MODPKG_MAX_MODULES];
int modpkg_nmodules;

int modpkg_elf_check(const void *base, size_t size)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)base;

    if (size < sizeof(Elf64_Ehdr))
	return 0;

    /* Check ELF magic */
    if (ehdr->e_ident[EI_MAG0] != ELFMAG0 ||
	ehdr->e_ident[EI_MAG1] != ELFMAG1 ||
	ehdr->e_ident[EI_MAG2] != ELFMAG2 ||
	ehdr->e_ident[EI_MAG3] != ELFMAG3)
	return 0;

    /* Must be ELF64 */
    if (ehdr->e_ident[EI_CLASS] != ELFCLASS64)
	return 0;

    /* Must be little-endian */
    if (ehdr->e_ident[EI_DATA] != ELFDATA2LSB)
	return 0;

    if (!cpu_elf_machine_valid(ehdr->e_machine))
	return 0;

    return 1;
}

const struct qrv_ident *modpkg_elf_find_qrv(const void *base, size_t size)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)base;
    const Elf64_Shdr *shdr;
    const char *shstrtab;
    int i;

    if (!modpkg_elf_check(base, size))
	return NULL;

    /* Need section headers to find .qrv */
    if (ehdr->e_shoff == 0 || ehdr->e_shnum == 0)
	return NULL;
    if (ehdr->e_shstrndx == 0 || ehdr->e_shstrndx >= ehdr->e_shnum)
	return NULL;

    shdr = (const Elf64_Shdr *)((const uint8_t *)base + ehdr->e_shoff);

    /* Bounds check for section header table */
    if (ehdr->e_shoff + ehdr->e_shnum * sizeof(Elf64_Shdr) > size)
	return NULL;

    /* Get the section name string table */
    const Elf64_Shdr *strtab_sh = &shdr[ehdr->e_shstrndx];
    if (strtab_sh->sh_offset + strtab_sh->sh_size > size)
	return NULL;
    shstrtab = (const char *)base + strtab_sh->sh_offset;

    /* Search for .qrv section */
    for (i = 0; i < ehdr->e_shnum; i++) {
	if (shdr[i].sh_name >= strtab_sh->sh_size)
	    continue;
	const char *name = shstrtab + shdr[i].sh_name;
	if (name[0] == '.' && name[1] == 'q' && name[2] == 'r' &&
	    name[3] == 'v' && name[4] == '\0') {
	    if (shdr[i].sh_size < sizeof(struct qrv_ident))
		return NULL;
	    if (shdr[i].sh_offset + shdr[i].sh_size > size)
		return NULL;
	    const struct qrv_ident *qi =
		(const struct qrv_ident *)((const uint8_t *)base + shdr[i].sh_offset);
	    if (qi->qi_magic != QRV_MAGIC)
		return NULL;
	    return qi;
	}
    }

    return NULL;
}

/*
 * find_rtld_module — locate ld-qrv.so in modpkg_modules[].
 */
static const struct modpkg_module *find_rtld_module(void)
{
    for (int i = 0; i < modpkg_nmodules; i++) {
        if (modpkg_modules[i].type != QRV_TYPE_SHLIB)
            continue;
        const char *bn = modpkg_modules[i].name;
        const char *p;
        for (p = bn; *p; p++)
            if (*p == '/') bn = p + 1;
        if (strcmp(bn, "ld-qrv.so") == 0)
            return &modpkg_modules[i];
    }
    return NULL;
}

/*
 * load_rtld_sv39 — load ld-qrv.so into a user address space at RTLD_LOAD_BASE.
 *
 * Parses PT_LOAD segments from the raw ELF data recorded in modpkg_modules[],
 * allocates physical pages, copies file data + zeroes BSS, and maps them
 * into pgdir at RTLD_LOAD_BASE + p_vaddr.
 *
 * Returns the user-space entry point (RTLD_LOAD_BASE + e_entry), or 0 on failure.
 */
static uintptr_t load_rtld_sv39(pagetable_t pgdir,
                                 const struct modpkg_module *rtld_mod)
{
    const void *base = (const void *)rtld_mod->load_base;
    size_t size = rtld_mod->load_size;
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)base;
    const Elf64_Phdr *phdr;

    if (!modpkg_elf_check(base, size))
        return 0;
    if (ehdr->e_phoff == 0 || ehdr->e_phnum == 0)
        return 0;

    phdr = (const Elf64_Phdr *)((const uint8_t *)base + ehdr->e_phoff);

    for (int i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_LOAD)
            continue;

        uintptr_t seg_va = RTLD_LOAD_BASE + (uintptr_t)phdr[i].p_vaddr;
        size_t seg_memsz = (size_t)phdr[i].p_memsz;
        size_t seg_filesz = (size_t)phdr[i].p_filesz;
        size_t page_off = seg_va & (PGSIZE - 1);

        size_t alloc_sz = PGROUNDUP(page_off + seg_memsz);
        uint8_t *phys = (uint8_t *)_scalloc_pgalign(alloc_sz);
        if (phys == NULL) {
            kprintf("modpkg_elf: ld-qrv.so: segment alloc failed (%lu bytes)\n",
                    (unsigned long)alloc_sz);
            return 0;
        }

        if (seg_filesz > 0) {
            if (phdr[i].p_offset + seg_filesz > size) {
                kprintf("modpkg_elf: ld-qrv.so: segment %d overflows file\n", i);
                return 0;
            }
            const uint8_t *src = (const uint8_t *)base + phdr[i].p_offset;
            memcpy(phys + page_off, src, seg_filesz);
        }

        if (seg_memsz > seg_filesz)
            memset(phys + page_off + seg_filesz, 0, seg_memsz - seg_filesz);

        uint64_t flags = PTE_V | PTE_U;
        if (phdr[i].p_flags & PF_R) flags |= PTE_R;
        if (phdr[i].p_flags & PF_W) flags |= PTE_W;
        if (phdr[i].p_flags & PF_X) flags |= PTE_X;

        paddr_t seg_pa = PTR_TO_PHYS(phys);
        if (cpu_map_pages(pgdir, PGROUNDDOWN(seg_va), seg_pa,
                          alloc_sz, flags) != 0) {
            kprintf("modpkg_elf: ld-qrv.so: map failed for segment %d\n", i);
            return 0;
        }

        LOGF_D("  rtld segment %d: VA %lx-%lx -> PA %lx flags=%lx\n",
               i, (unsigned long)PGROUNDDOWN(seg_va),
               (unsigned long)(PGROUNDDOWN(seg_va) + alloc_sz),
               (unsigned long)seg_pa,
               (unsigned long)flags);
    }

    /*
     * Apply RELATIVE relocations so the rtld's GOT entries are
     * valid before it can self-relocate.  JUMP_SLOT relocations are NOT
     * applied here — the rtld handles those itself via reloc_plt().
     * With -Bsymbolic, no PLT calls occur during self-relocation.
     *
     * Find PT_DYNAMIC → parse DT_RELA/DT_RELASZ.
     */
    const Elf64_Phdr *dyn_phdr = NULL;
    for (int i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_DYNAMIC) {
            dyn_phdr = &phdr[i];
            break;
        }
    }

    if (dyn_phdr != NULL) {
        const Elf64_Dyn *dyn =
            (const Elf64_Dyn *)((const uint8_t *)base + dyn_phdr->p_offset);
        const Elf64_Rela *rela = NULL;
        size_t relasz = 0;

        for (int i = 0; dyn[i].d_tag != DT_NULL; i++) {
            if (dyn[i].d_tag == DT_RELA)
                rela = (const Elf64_Rela *)((const uint8_t *)base +
                                             dyn[i].d_un.d_ptr);
            else if (dyn[i].d_tag == DT_RELASZ)
                relasz = (size_t)dyn[i].d_un.d_val;
        }

        /* Apply RELATIVE relocations from .rela.dyn */
        if (rela != NULL && relasz > 0) {
            size_t nrelocs = relasz / sizeof(Elf64_Rela);
            int applied = 0;
            for (size_t i = 0; i < nrelocs; i++) {
                uint32_t type = ELF64_R_TYPE(rela[i].r_info);
                uintptr_t target_va = RTLD_LOAD_BASE + rela[i].r_offset;
                paddr_t target_pa = cpu_va2pa(pgdir, target_va);
                if (target_pa == 0) {
                    kprintf("modpkg_elf: ld-qrv.so: reloc VA %lx not mapped\n",
                            (unsigned long)target_va);
                    continue;
                }
                uintptr_t P = (uintptr_t)PHYS_TO_PTR(target_pa);
                if (cpu_apply_rel_relative(type, P, RTLD_LOAD_BASE,
                                           rela[i].r_addend))
                    applied++;
            }
            kprintf("modpkg: ld-qrv.so: applied %d/%lu RELATIVE relocations\n",
                    applied, (unsigned long)nrelocs);
        }

    }

    uintptr_t entry = RTLD_LOAD_BASE + (uintptr_t)ehdr->e_entry;

    kprintf("modpkg: loaded ld-qrv.so at VA %lx, entry=%lx\n",
            (unsigned long)RTLD_LOAD_BASE, (unsigned long)entry);

    return entry;
}

/*
 * Auxv entry as expected by FreeBSD rtld (both fields are long = 8 bytes on RV64).
 */
struct rtld_auxv {
    long a_type;
    long a_val;
};

/*
 * build_user_stack — construct the initial stack for _rtld().
 *
 * Layout (growing downward from stack_va_top):
 *   [string data: prog_name]
 *   [auxv entries + AT_NULL terminator]
 *   [NULL]                 ← end of envp
 *   [NULL]                 ← end of argv
 *   [argv[0] pointer]      ← points to prog_name string on stack
 *   [argc = 1]
 *   ^^^ sp points here (16-byte aligned)
 *
 * Returns user VA of sp, or 0 on failure.
 */
static uintptr_t build_user_stack(paddr_t stack_pa, uintptr_t stack_va_top,
                                   const char *prog_name,
                                   uintptr_t phdr_va, int phnum,
                                   uintptr_t prog_entry,
                                   uintptr_t rtld_base)
{
    uint8_t *page = (uint8_t *)PHYS_TO_PTR(stack_pa);
    uintptr_t stack_va_base = stack_va_top - PGSIZE;
    size_t name_len = strlen(prog_name) + 1;

    /*
     * Work from the top of the page downward.
     * pos tracks offset within the physical page.
     *
     * Layout (high to low):
     *   [string data]           ← unaligned, variable length
     *   --- 16-byte alignment boundary ---
     *   [auxv entries]          ← 16 bytes each, naturally aligned
     *   [envp NULL]             ← 8 bytes
     *   [argv NULL]             ← 8 bytes
     *   [argv[0]]               ← 8 bytes
     *   [argc]                  ← 8 bytes
     *   ^^^ sp points here (16-byte aligned because 4 * 8 = 32
     *       below the aligned auxv base)
     */
    size_t pos = PGSIZE;

    /* Place prog_name string at top of stack */
    pos -= name_len;
    memcpy(page + pos, prog_name, name_len);
    uintptr_t name_va = stack_va_base + pos;

    /* Align down to 16 bytes before placing structured data */
    pos &= ~(size_t)15;

    /* Auxv entries (6 entries + AT_NULL terminator = 7) */
    struct rtld_auxv auxv[] = {
        { 7 /* AT_BASE */,  (long)rtld_base },
        { 3 /* AT_PHDR */,  (long)phdr_va },
        { 5 /* AT_PHNUM */, phnum },
        { 4 /* AT_PHENT */, sizeof(Elf64_Phdr) },
        { 9 /* AT_ENTRY */, (long)prog_entry },
        { 6 /* AT_PAGESZ */, PGSIZE },
        { 0 /* AT_NULL */,  0 },
    };
    size_t auxv_sz = sizeof(auxv);
    pos -= auxv_sz;
    memcpy(page + pos, auxv, auxv_sz);

    /* NULL (end of envp) */
    pos -= sizeof(long);
    *(long *)(page + pos) = 0;

    /* NULL (end of argv) */
    pos -= sizeof(long);
    *(long *)(page + pos) = 0;

    /* argv[0] = pointer to prog_name string */
    pos -= sizeof(long);
    *(long *)(page + pos) = (long)name_va;

    /* argc = 1 */
    pos -= sizeof(long);
    *(long *)(page + pos) = 1;

    uintptr_t user_sp = stack_va_base + pos;
    return user_sp;
}

/*
 * modpkg_elf_load_sv39 — load a user ELF binary with Sv39 page tables.
 *
 * Allocates a user page table, copies each PT_LOAD segment into
 * freshly allocated physical pages, maps them at the ELF virtual
 * addresses, and sets up the user stack.
 *
 * For dynamically-linked executables (!is_static), also loads ld-qrv.so
 * into the same address space and builds an initial stack with auxv
 * so the rtld can relocate the executable.
 *
 * Returns the entry point address, or 0 on failure.
 * The modpkg_module is populated with pgdir and user_sp.
 */
static uintptr_t modpkg_elf_load_sv39(const void *base, size_t size,
                                       const char *name,
                                       struct modpkg_module *m)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)base;
    const Elf64_Phdr *phdr;
    int i;

    phdr = (const Elf64_Phdr *)((const uint8_t *)base + ehdr->e_phoff);

    /* Create user root page table */
    pagetable_t pgdir = cpu_pgdir_create();
    if (pgdir == NULL) {
        kprintf("modpkg_elf: %s: failed to allocate page table\n", name);
        return 0;
    }

    uintptr_t load_lo = ~(uintptr_t)0;
    uintptr_t load_hi = 0;

    for (i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_LOAD)
            continue;

        uintptr_t seg_va = (uintptr_t)phdr[i].p_vaddr;
        size_t seg_memsz = (size_t)phdr[i].p_memsz;
        size_t seg_filesz = (size_t)phdr[i].p_filesz;
        uintptr_t seg_end = seg_va + seg_memsz;
        size_t page_off = seg_va & (PGSIZE - 1);

        if (seg_va < load_lo)
            load_lo = seg_va;
        if (seg_end > load_hi)
            load_hi = seg_end;

        /* Allocate page-aligned physical pages for this segment */
        size_t alloc_sz = PGROUNDUP(page_off + seg_memsz);
        uint8_t *phys = (uint8_t *)_scalloc_pgalign(alloc_sz);
        if (phys == NULL) {
            kprintf("modpkg_elf: %s: segment alloc failed (%lu bytes)\n",
                    name, (unsigned long)alloc_sz);
            cpu_pgdir_free(pgdir);
            return 0;
        }

        /* Copy file data at correct sub-page offset */
        if (seg_filesz > 0) {
            if (phdr[i].p_offset + seg_filesz > size) {
                kprintf("modpkg_elf: %s: segment %d overflows file\n", name, i);
                cpu_pgdir_free(pgdir);
                return 0;
            }
            const uint8_t *src = (const uint8_t *)base + phdr[i].p_offset;
            memcpy(phys + page_off, src, seg_filesz);
        }

        /* Zero BSS */
        if (seg_memsz > seg_filesz)
            memset(phys + page_off + seg_filesz, 0, seg_memsz - seg_filesz);

        /* Determine PTE flags */
        uint64_t flags = PTE_V | PTE_U;
        if (phdr[i].p_flags & PF_R) flags |= PTE_R;
        if (phdr[i].p_flags & PF_W) flags |= PTE_W;
        if (phdr[i].p_flags & PF_X) flags |= PTE_X;

        /* Map segment pages at page-aligned address */
        paddr_t seg_pa = PTR_TO_PHYS(phys);
        if (cpu_map_pages(pgdir, PGROUNDDOWN(seg_va), seg_pa,
                          alloc_sz, flags) != 0) {
            kprintf("modpkg_elf: %s: map failed for segment %d\n", name, i);
            cpu_pgdir_free(pgdir);
            return 0;
        }

        LOGF_D("  segment %d: VA %lx-%lx -> PA %lx flags=%lx\n",
               i, (unsigned long)PGROUNDDOWN(seg_va),
               (unsigned long)(PGROUNDDOWN(seg_va) + alloc_sz),
               (unsigned long)seg_pa,
               (unsigned long)flags);
    }

    if (load_lo == ~(uintptr_t)0) {
        kprintf("modpkg_elf: %s: no PT_LOAD segments\n", name);
        cpu_pgdir_free(pgdir);
        return 0;
    }

    /* Extract PHDR virtual address (for auxv AT_PHDR) */
    uintptr_t phdr_va = 0;
    for (i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_PHDR) {
            phdr_va = (uintptr_t)phdr[i].p_vaddr;
            break;
        }
    }

    /* Allocate and map user stack (16 pages = 64KB, below TRAPFRAME) */
#define USER_STACK_PAGES 16
    uintptr_t stack_size = USER_STACK_PAGES * PGSIZE;
    uintptr_t stack_va = TRAPFRAME - stack_size;
    uint8_t *stack_ptr = (uint8_t *)_scalloc_pgalign(stack_size);
    paddr_t stack_pa = PTR_TO_PHYS(stack_ptr);
    if (stack_ptr == NULL || cpu_map_pages(pgdir, stack_va,
            stack_pa, stack_size,
            PTE_V | PTE_U | PTE_R | PTE_W) != 0) {
        kprintf("modpkg_elf: %s: stack mapping failed\n", name);
        cpu_pgdir_free(pgdir);
        return 0;
    }
    uintptr_t user_sp = TRAPFRAME; /* stack grows down from here */

    LOGF_D("  user stack: VA %lx-%lx -> PA %lx (%lu pages)\n",
           (unsigned long)stack_va, (unsigned long)TRAPFRAME,
           (unsigned long)stack_pa, (unsigned long)USER_STACK_PAGES);

    uintptr_t entry = (uintptr_t)ehdr->e_entry;

    kprintf("modpkg: loaded %s (sv39) at VA %lx, entry=%lx\n",
            name, (unsigned long)load_lo, (unsigned long)entry);

    /*
     * For dynamically-linked executables, load ld-qrv.so into the
     * same address space and build an initial stack with auxv so
     * the rtld can relocate the executable before jumping to it.
     */
    if (!m->is_static) {
        const struct modpkg_module *rtld_mod = find_rtld_module();
        if (rtld_mod == NULL) {
            kprintf("modpkg_elf: %s: dynamic but ld-qrv.so not found\n", name);
            cpu_pgdir_free(pgdir);
            return 0;
        }

        uintptr_t rtld_entry = load_rtld_sv39(pgdir, rtld_mod);
        if (rtld_entry == 0) {
            kprintf("modpkg_elf: %s: failed to load ld-qrv.so\n", name);
            cpu_pgdir_free(pgdir);
            return 0;
        }

        /* Pass PA of the topmost stack page (where argv/auxv go) */
        user_sp = build_user_stack(stack_pa + stack_size - PGSIZE, TRAPFRAME,
                                    name, phdr_va, ehdr->e_phnum,
                                    entry, RTLD_LOAD_BASE);
        if (user_sp == 0) {
            kprintf("modpkg_elf: %s: failed to build user stack\n", name);
            cpu_pgdir_free(pgdir);
            return 0;
        }

        kprintf("modpkg: %s is dynamic, entering via ld-qrv.so at %lx, sp=%lx\n",
                name, (unsigned long)rtld_entry, (unsigned long)user_sp);
        entry = rtld_entry;
    }

    /* Populate module entry */
    m->pgdir = pgdir;
    m->user_sp = user_sp;

    return entry;
}

/*
 * modpkg_elf_load_bare — load a user ELF binary in bare-mode (MMU off).
 *
 * Copies PT_LOAD segments directly to their link addresses (which are
 * physical addresses when linked for bare-mode).
 */
static uintptr_t modpkg_elf_load_bare(const void *base, size_t size,
                                       const char *name,
                                       struct modpkg_module *m)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)base;
    const Elf64_Phdr *phdr;
    int i;

    phdr = (const Elf64_Phdr *)((const uint8_t *)base + ehdr->e_phoff);

    uintptr_t load_lo = ~(uintptr_t)0;
    uintptr_t load_hi = 0;

    for (i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_LOAD)
            continue;

        uintptr_t seg_start = (uintptr_t)phdr[i].p_vaddr;
        uintptr_t seg_end = seg_start + (size_t)phdr[i].p_memsz;

        if (seg_start < load_lo)
            load_lo = seg_start;
        if (seg_end > load_hi)
            load_hi = seg_end;

        const uint8_t *src = (const uint8_t *)base + phdr[i].p_offset;
        uint8_t *dst = (uint8_t *)seg_start;

        /* Copy file data */
        if (phdr[i].p_filesz > 0) {
            if (phdr[i].p_offset + phdr[i].p_filesz > size) {
                kprintf("modpkg_elf: %s: segment %d overflows file\n",
                        name, i);
                return 0;
            }
            memcpy(dst, src, (size_t)phdr[i].p_filesz);
        }

        /* Zero BSS (memsz > filesz) */
        if (phdr[i].p_memsz > phdr[i].p_filesz) {
            memset(dst + phdr[i].p_filesz, 0,
                   (size_t)(phdr[i].p_memsz - phdr[i].p_filesz));
        }
    }

    if (load_lo == ~(uintptr_t)0) {
        kprintf("modpkg_elf: %s: no PT_LOAD segments\n", name);
        return 0;
    }

    m->load_base = load_lo;
    m->load_size = (size_t)(load_hi - load_lo);

    kprintf("modpkg: loaded %s at %p, entry=%p\n",
            name, (void *)load_lo, (void *)(uintptr_t)ehdr->e_entry);

    return (uintptr_t)ehdr->e_entry;
}

uintptr_t modpkg_elf_load(const void *base, size_t size, const char *name)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)base;

    if (!modpkg_elf_check(base, size))
        return 0;

    if (ehdr->e_phoff == 0 || ehdr->e_phnum == 0)
        return 0;

    if (ehdr->e_phoff + ehdr->e_phnum * sizeof(Elf64_Phdr) > size)
        return 0;

    uintptr_t entry;

    /* Record in module table first so sv39 path can populate it */
    if (modpkg_nmodules >= MODPKG_MAX_MODULES)
        return 0;

    const struct qrv_ident *qi = modpkg_elf_find_qrv(base, size);
    struct modpkg_module *m = &modpkg_modules[modpkg_nmodules];
    strncpy(m->name, name, sizeof(m->name) - 1);
    m->name[sizeof(m->name) - 1] = '\0';
    m->type = qi ? qi->qi_type : 0;
    m->pgdir = NULL;
    m->user_sp = 0;

    /* Check for PT_INTERP to determine static vs dynamic */
    {
        const Elf64_Phdr *ph =
            (const Elf64_Phdr *)((const uint8_t *)base + ehdr->e_phoff);
        int has_interp = 0;
        for (int j = 0; j < ehdr->e_phnum; j++) {
            if (ph[j].p_type == PT_INTERP) {
                has_interp = 1;
                break;
            }
        }
        m->is_static = !has_interp;
    }

    if (__cpu_flags & CPU_FLAG_MMU) {
        entry = modpkg_elf_load_sv39(base, size, name, m);
    } else {
        entry = modpkg_elf_load_bare(base, size, name, m);
    }

    if (entry == 0)
        return 0;

    m->entry = entry;
    modpkg_nmodules++;

    return entry;
}

/*
 * CPIO callback: examine each file and load ELF modules.
 */
static void modpkg_load_cb(const cpio_file_info_t *info, void *data)
{
    (void)data;

    /* Skip directories and empty entries */
    if (info->filesize == 0)
	return;

    /* Check if it's an ELF binary */
    if (!modpkg_elf_check(info->data, info->filesize))
	return;

    const struct qrv_ident *qi = modpkg_elf_find_qrv(info->data, info->filesize);
    if (qi == NULL) {
	LOGF_D("modpkg: %s: ELF but no .qrv section, skipping\n", info->filename);
	return;
    }

    switch (qi->qi_type) {
    case QRV_TYPE_EXEC:
	/* Executable: record for loading after all libraries are scanned */
	if (modpkg_nmodules < MODPKG_MAX_MODULES) {
	    struct modpkg_module *m = &modpkg_modules[modpkg_nmodules++];
	    strncpy(m->name, info->filename, sizeof(m->name) - 1);
	    m->name[sizeof(m->name) - 1] = '\0';
	    m->type = QRV_TYPE_EXEC;
	    m->entry = 0;
	    m->load_base = (uintptr_t)info->data;
	    m->load_size = info->filesize;
	    LOGF_I("modpkg: %s: executable (recorded)\n", info->filename);
	}
	break;

    case QRV_TYPE_QKX:
	/* Kernel extension: record but don't load yet */
	if (modpkg_nmodules < MODPKG_MAX_MODULES) {
	    struct modpkg_module *m = &modpkg_modules[modpkg_nmodules++];
	    strncpy(m->name, info->filename, sizeof(m->name) - 1);
	    m->name[sizeof(m->name) - 1] = '\0';
	    m->type = QRV_TYPE_QKX;
	    m->entry = 0;
	    m->load_base = (uintptr_t)info->data;
	    m->load_size = info->filesize;
	    LOGF_I("modpkg: %s: kernel extension (recorded)\n", info->filename);
	}
	break;

    case QRV_TYPE_SHLIB:
	/* Shared library: record for later */
	if (modpkg_nmodules < MODPKG_MAX_MODULES) {
	    struct modpkg_module *m = &modpkg_modules[modpkg_nmodules++];
	    strncpy(m->name, info->filename, sizeof(m->name) - 1);
	    m->name[sizeof(m->name) - 1] = '\0';
	    m->type = QRV_TYPE_SHLIB;
	    m->entry = 0;
	    m->load_base = (uintptr_t)info->data;
	    m->load_size = info->filesize;
	    LOGF_I("modpkg: %s: shared library (recorded)\n", info->filename);
	}
	break;

    default:
	kprintf("modpkg: %s: unknown QRV type %d\n", info->filename, qi->qi_type);
	break;
    }
}

void modpkg_load_modules(const uint8_t *cpio_base, size_t cpio_size)
{
    modpkg_nmodules = 0;

    /* Pass 1: scan all CPIO entries, record modules by type.
     * Executables are NOT loaded yet — shared libraries must be
     * available first (the loader needs ld-qrv.so for dynamic exes). */
    cpio_iterate(cpio_base, cpio_size, modpkg_load_cb, NULL);

    /* Pass 2: load executables now that all libraries are recorded. */
    for (int i = 0; i < modpkg_nmodules; i++) {
        struct modpkg_module *m = &modpkg_modules[i];
        if (m->type == QRV_TYPE_EXEC && m->entry == 0) {
            modpkg_elf_load((const void *)m->load_base, m->load_size, m->name);
        }
    }

    kprintf("modpkg: %d module(s) found\n", modpkg_nmodules);
}

const struct modpkg_module *modpkg_find_module(uint16_t type)
{
    int i;
    for (i = 0; i < modpkg_nmodules; i++) {
	if (modpkg_modules[i].type == type)
	    return &modpkg_modules[i];
    }
    return NULL;
}
