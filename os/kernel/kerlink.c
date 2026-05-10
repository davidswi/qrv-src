/*
 * kerlink.c — In-kernel ELF linker for .qkx modules and shared libraries
 *
 * Links ET_REL (relocatable) ELF64 objects into the running kernel by
 * resolving symbols against ksymtab and applying relocations via the
 * cpu_apply_reloc() interface (implemented in arch/<cpu>/).
 *
 * Also loads ET_DYN (shared libraries) by mapping PT_LOAD segments,
 * applying dynamic relocations, and exporting their symbols for use
 * by subsequently loaded .qkx modules.
 *
 * License: Apache 2.0
 */

#include "externs.h"
#include <sys/elf.h>
#include <elf/elf_dyn.h>
#include <cpu_elf.h>
#include "ksymtab.h"
#include "kerlink.h"

/* Maximum number of unresolved symbols to print individually */
#define KERLINK_MAX_UNRESOLVED_PRINT  16

/* Maximum exported symbols from all loaded shared libraries */
#define KERLINK_MAX_SHLIB_SYMS  1024

/* DT_RELACOUNT — not in our elf_dyn.h */
#ifndef DT_RELACOUNT
#define DT_RELACOUNT  0x6ffffff9
#endif

/*
 * Per-section runtime info: where we loaded each section in memory.
 */
struct section_info {
    uintptr_t runtime_addr;     /* allocated address (0 if not loaded) */
    size_t    size;
};

/*
 * Shared library symbol table — populated by kerlink_load_shlib(),
 * searched by kerlink_load_qkx() as a fallback after ksymtab.
 */
struct shlib_sym {
    const char *name;
    uintptr_t   addr;
};

static struct shlib_sym shlib_syms[KERLINK_MAX_SHLIB_SYMS];
static unsigned shlib_nsyms;

static uintptr_t shlib_lookup(const char *name)
{
    unsigned i;
    for (i = 0; i < shlib_nsyms; i++) {
        if (strcmp(shlib_syms[i].name, name) == 0)
            return shlib_syms[i].addr;
    }
    return 0;
}

/* ================================================================
 * Shared library (ET_DYN) loading
 * ================================================================ */

/*
 * Load and link a shared library (ET_DYN ELF).
 *
 * Steps:
 *   1. Parse PT_LOAD segments, allocate memory, copy data
 *   2. Find PT_DYNAMIC, parse .dynsym/.dynstr
 *   3. Resolve undefined symbols against ksymtab
 *   4. Apply .rela.dyn and .rela.plt relocations
 *   5. Export defined symbols into shlib_syms[] for later use
 *
 * Returns 1 on success, 0 on failure.
 */
int kerlink_load_shlib(const void *elf_base, size_t elf_size,
                       const char *name)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)elf_base;
    const uint8_t *base = (const uint8_t *)elf_base;
    const Elf64_Phdr *phdr;
    int i;

    /* --- Validate ELF header --- */

    if (elf_size < sizeof(Elf64_Ehdr))
        crash_halt("kerlink: %s: too small for ELF header\n", name);

    if (ehdr->e_ident[EI_MAG0] != ELFMAG0 ||
        ehdr->e_ident[EI_MAG1] != ELFMAG1 ||
        ehdr->e_ident[EI_MAG2] != ELFMAG2 ||
        ehdr->e_ident[EI_MAG3] != ELFMAG3)
        crash_halt("kerlink: %s: not an ELF file\n", name);

    if (ehdr->e_ident[EI_CLASS] != ELFCLASS64 ||
        ehdr->e_ident[EI_DATA] != ELFDATA2LSB ||
        !cpu_elf_machine_valid(ehdr->e_machine))
        crash_halt("kerlink: %s: not a valid ELF64 LE binary\n", name);

    if (ehdr->e_type != ET_DYN)
        crash_halt("kerlink: %s: not ET_DYN (type=%d)\n", name, ehdr->e_type);

    if (ehdr->e_phoff == 0 || ehdr->e_phnum == 0)
        crash_halt("kerlink: %s: no program headers\n", name);

    phdr = (const Elf64_Phdr *)(base + ehdr->e_phoff);

    kprintf("kerlink: %s: ET_DYN, %d program headers\n",
            name, ehdr->e_phnum);

    /* --- Phase 1: Determine load span and allocate memory --- */

    uintptr_t vaddr_lo = ~(uintptr_t)0;
    uintptr_t vaddr_hi = 0;

    for (i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_LOAD)
            continue;
        uintptr_t seg_start = (uintptr_t)phdr[i].p_vaddr;
        uintptr_t seg_end = seg_start + (size_t)phdr[i].p_memsz;
        if (seg_start < vaddr_lo)
            vaddr_lo = seg_start;
        if (seg_end > vaddr_hi)
            vaddr_hi = seg_end;
    }

    if (vaddr_lo >= vaddr_hi)
        crash_halt("kerlink: %s: no PT_LOAD segments\n", name);

    /* Align to page boundary */
    vaddr_lo &= ~(uintptr_t)0xFFF;
    size_t total_size = vaddr_hi - vaddr_lo;
    total_size = (total_size + 0xFFF) & ~(size_t)0xFFF;

    uint8_t *load_mem = (uint8_t *)_scalloc(total_size);
    if (load_mem == NULL)
        crash_halt("kerlink: %s: failed to allocate %lu bytes\n",
                   name, (unsigned long)total_size);

    /* Load bias: the difference between allocated address and ELF vaddr */
    uintptr_t bias = (uintptr_t)load_mem - vaddr_lo;

    kprintf("kerlink: %s: allocated %lu bytes at %p (bias=0x%lx)\n",
            name, (unsigned long)total_size, load_mem,
            (unsigned long)bias);

    /* --- Phase 2: Copy PT_LOAD segments --- */

    for (i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type != PT_LOAD)
            continue;

        uintptr_t seg_va = (uintptr_t)phdr[i].p_vaddr + bias;
        size_t seg_filesz = (size_t)phdr[i].p_filesz;
        size_t seg_memsz = (size_t)phdr[i].p_memsz;

        /* Copy file data */
        if (seg_filesz > 0) {
            if (phdr[i].p_offset + seg_filesz > elf_size) {
                kprintf("kerlink: %s: segment %d overflows file\n", name, i);
                continue;
            }
            memcpy((void *)seg_va, base + phdr[i].p_offset, seg_filesz);
        }

        /* Zero BSS portion */
        if (seg_memsz > seg_filesz)
            memset((void *)(seg_va + seg_filesz), 0,
                   seg_memsz - seg_filesz);

        LOGF_D("kerlink:   PT_LOAD[%d]: VA %lx  filesz=%lu memsz=%lu\n",
               i, (unsigned long)seg_va,
               (unsigned long)seg_filesz, (unsigned long)seg_memsz);
    }

    /* --- Phase 3: Find PT_DYNAMIC and parse dynamic entries --- */

    const Elf64_Dyn *dyn = NULL;
    size_t dyn_count = 0;

    for (i = 0; i < ehdr->e_phnum; i++) {
        if (phdr[i].p_type == PT_DYNAMIC) {
            dyn = (const Elf64_Dyn *)((uintptr_t)phdr[i].p_vaddr + bias);
            dyn_count = (size_t)(phdr[i].p_memsz / sizeof(Elf64_Dyn));
            break;
        }
    }

    if (dyn == NULL)
        crash_halt("kerlink: %s: no PT_DYNAMIC\n", name);

    /* Extract key dynamic entries */
    const Elf64_Sym *dynsym = NULL;
    const char *dynstr = NULL;
    const Elf64_Rela *rela_dyn = NULL;
    size_t rela_dyn_sz = 0;
    const Elf64_Rela *rela_plt = NULL;
    size_t rela_plt_sz = 0;
    size_t syment = sizeof(Elf64_Sym);

    for (i = 0; (size_t)i < dyn_count && dyn[i].d_tag != DT_NULL; i++) {
        switch (dyn[i].d_tag) {
        case DT_SYMTAB:
            dynsym = (const Elf64_Sym *)(dyn[i].d_un.d_ptr + bias);
            break;
        case DT_STRTAB:
            dynstr = (const char *)(dyn[i].d_un.d_ptr + bias);
            break;
        case DT_RELA:
            rela_dyn = (const Elf64_Rela *)(dyn[i].d_un.d_ptr + bias);
            break;
        case DT_RELASZ:
            rela_dyn_sz = (size_t)dyn[i].d_un.d_val;
            break;
        case DT_JMPREL:
            rela_plt = (const Elf64_Rela *)(dyn[i].d_un.d_ptr + bias);
            break;
        case DT_PLTRELSZ:
            rela_plt_sz = (size_t)dyn[i].d_un.d_val;
            break;
        case DT_SYMENT:
            syment = (size_t)dyn[i].d_un.d_val;
            break;
        }
    }

    if (dynsym == NULL || dynstr == NULL)
        crash_halt("kerlink: %s: missing .dynsym or .dynstr\n", name);

    /*
     * Count dynamic symbols.
     * ET_DYN doesn't directly tell us the symbol count, but the symbols
     * are between SYMTAB and STRTAB (they're adjacent in the ELF layout).
     */
    size_t dynsym_count = 0;
    if (dynstr > (const char *)dynsym) {
        dynsym_count = (size_t)((const char *)dynstr - (const char *)dynsym)
                       / syment;
    }

    kprintf("kerlink: %s: %lu dynamic symbols\n",
            name, (unsigned long)dynsym_count);

    /* --- Phase 4: Apply dynamic relocations --- */

    unsigned relocs_applied = 0;
    unsigned relocs_undef = 0;

    /* Helper: resolve a dynamic symbol index */
    #define RESOLVE_DYNSYM(sym_idx, out_addr, out_resolved) do {          \
        (out_resolved) = 0;                                                \
        (out_addr) = 0;                                                    \
        if ((sym_idx) == 0) {                                              \
            /* Symbol 0 = STN_UNDEF, used by RELATIVE relocs */             \
            (out_addr) = bias;                                             \
            (out_resolved) = 1;                                            \
        } else if ((sym_idx) < dynsym_count) {                             \
            const Elf64_Sym *ds = &dynsym[(sym_idx)];                      \
            if (ds->st_shndx != SHN_UNDEF) {                              \
                /* Defined in this library */                               \
                uintptr_t sym_val = (uintptr_t)ds->st_value + bias;        \
                /* Check ksymtab override for weak symbols */               \
                if (ELF64_ST_BIND(ds->st_info) == STB_WEAK &&             \
                    ds->st_name != 0) {                                    \
                    uintptr_t kaddr = ksym_lookup(dynstr + ds->st_name);   \
                    if (kaddr != 0)                                        \
                        sym_val = kaddr;                                   \
                }                                                          \
                (out_addr) = sym_val;                                      \
                (out_resolved) = 1;                                        \
            } else {                                                       \
                /* Undefined — look up in ksymtab */                       \
                const char *sn = dynstr + ds->st_name;                     \
                uintptr_t kaddr = ksym_lookup(sn);                         \
                if (kaddr != 0) {                                          \
                    (out_addr) = kaddr;                                    \
                    (out_resolved) = 1;                                    \
                } else {                                                   \
                    kprintf("kerlink: %s: unresolved: %s\n", name, sn);    \
                    relocs_undef++;                                        \
                }                                                          \
            }                                                              \
        }                                                                  \
    } while (0)

    /*
     * Apply .rela.dyn relocations.
     * RELASZ may include PLTRELSZ — subtract to avoid double-applying.
     */
    if (rela_dyn != NULL && rela_dyn_sz > rela_plt_sz)
        rela_dyn_sz -= rela_plt_sz;
    if (rela_dyn != NULL && rela_dyn_sz > 0) {
        unsigned nrels = (unsigned)(rela_dyn_sz / sizeof(Elf64_Rela));
        unsigned j;

        for (j = 0; j < nrels; j++) {
            const Elf64_Rela *rel = &rela_dyn[j];
            uint32_t rtype = ELF64_R_TYPE(rel->r_info);
            uint32_t sym_idx = ELF64_R_SYM(rel->r_info);
            uintptr_t P = (uintptr_t)rel->r_offset + bias;

            if (cpu_apply_rel_relative(rtype, P, bias, rel->r_addend)) {
                relocs_applied++;
            } else {
                uintptr_t S;
                int resolved;
                RESOLVE_DYNSYM(sym_idx, S, resolved);
                if (resolved) {
                    int rc = cpu_apply_reloc(rel, rtype, S, P, 1, name);
                    if (rc > 0)
                        relocs_applied++;
                }
            }
        }
    }

    /* Apply .rela.plt relocations */
    if (rela_plt != NULL && rela_plt_sz > 0) {
        unsigned nrels = (unsigned)(rela_plt_sz / sizeof(Elf64_Rela));
        unsigned j;

        for (j = 0; j < nrels; j++) {
            const Elf64_Rela *rel = &rela_plt[j];
            uint32_t rtype = ELF64_R_TYPE(rel->r_info);
            uint32_t sym_idx = ELF64_R_SYM(rel->r_info);
            uintptr_t P = (uintptr_t)rel->r_offset + bias;
            uintptr_t S;
            int resolved;
            RESOLVE_DYNSYM(sym_idx, S, resolved);
            if (resolved) {
                int rc = cpu_apply_reloc(rel, rtype, S, P, 1, name);
                if (rc > 0)
                    relocs_applied++;
            }
        }
    }

    #undef RESOLVE_DYNSYM

    kprintf("kerlink: %s: applied %u dynamic relocations",
            name, relocs_applied);
    if (relocs_undef > 0) {
        kprintf(" (%u unresolved)\n", relocs_undef);
        crash_halt("kerlink: %s: %u unresolved symbol(s) -- system halted\n",
                   name, relocs_undef);
    }
    kprintf("\n");

    cpu_icache_sync();

    /* --- Phase 5: Export defined symbols into shlib_syms[] --- */

    unsigned exported = 0;
    for (i = 1; (size_t)i < dynsym_count; i++) {
        const Elf64_Sym *ds = &dynsym[i];

        /* Only export defined, named symbols */
        if (ds->st_shndx == SHN_UNDEF || ds->st_name == 0)
            continue;
        unsigned char stype = ELF64_ST_TYPE(ds->st_info);
        if (stype != STT_FUNC && stype != STT_OBJECT && stype != STT_NOTYPE)
            continue;

        if (shlib_nsyms >= KERLINK_MAX_SHLIB_SYMS) {
            kprintf("kerlink: %s: shlib symbol table full (%u)\n",
                    name, KERLINK_MAX_SHLIB_SYMS);
            break;
        }

        const char *sname = dynstr + ds->st_name;
        uintptr_t saddr = (uintptr_t)ds->st_value + bias;

        /*
         * If ksymtab has a strong version of this symbol (kercalls.c),
         * export the ksymtab address so that taskman gets the kernel
         * version, not the libc ecall stub.
         */
        if (ELF64_ST_BIND(ds->st_info) == STB_WEAK) {
            uintptr_t kaddr = ksym_lookup(sname);
            if (kaddr != 0)
                saddr = kaddr;
        }

        shlib_syms[shlib_nsyms].name = sname;
        shlib_syms[shlib_nsyms].addr = saddr;
        shlib_nsyms++;
        exported++;
    }

    kprintf("kerlink: %s: exported %u symbols for dynamic linking\n",
            name, exported);

    return 1;
}

/* ================================================================
 * Relocatable object (.qkx) loading
 * ================================================================ */

/*
 * Derive the entry symbol name from the module filename.
 * E.g. "boot/taskman.qkx" → "taskman_main".
 * Caller must provide buf of at least bufsize bytes.
 */
static void make_entry_name(const char *name, char *buf, size_t bufsize)
{
    /* Find basename */
    const char *bn = name;
    const char *p;
    for (p = name; *p; p++) {
        if (*p == '/')
            bn = p + 1;
    }

    /* Copy basename, stop at '.' or end */
    size_t i = 0;
    for (p = bn; *p && *p != '.' && i + 6 < bufsize; p++)
        buf[i++] = *p;

    /* Append "_main\0" */
    buf[i++] = '_';
    buf[i++] = 'm';
    buf[i++] = 'a';
    buf[i++] = 'i';
    buf[i++] = 'n';
    buf[i] = '\0';
}

/*
 * Main entry: load and link a .qkx kernel extension.
 */
uintptr_t kerlink_load_qkx(const void *elf_base, size_t elf_size,
                             const char *name)
{
    const Elf64_Ehdr *ehdr = (const Elf64_Ehdr *)elf_base;
    const uint8_t *base = (const uint8_t *)elf_base;
    const Elf64_Shdr *shdr;
    const char *shstrtab;
    struct section_info *sinfo;
    int i;

    /* --- Validate ELF header --- */

    if (elf_size < sizeof(Elf64_Ehdr))
        crash_halt("kerlink: %s: too small for ELF header\n", name);

    if (ehdr->e_ident[EI_MAG0] != ELFMAG0 ||
        ehdr->e_ident[EI_MAG1] != ELFMAG1 ||
        ehdr->e_ident[EI_MAG2] != ELFMAG2 ||
        ehdr->e_ident[EI_MAG3] != ELFMAG3)
        crash_halt("kerlink: %s: not an ELF file\n", name);

    if (ehdr->e_ident[EI_CLASS] != ELFCLASS64 ||
        ehdr->e_ident[EI_DATA] != ELFDATA2LSB ||
        !cpu_elf_machine_valid(ehdr->e_machine))
        crash_halt("kerlink: %s: not a valid ELF64 LE binary\n", name);

    if (ehdr->e_type != ET_REL)
        crash_halt("kerlink: %s: not ET_REL (type=%d)\n", name, ehdr->e_type);

    if (ehdr->e_shoff == 0 || ehdr->e_shnum == 0)
        crash_halt("kerlink: %s: no section headers\n", name);

    shdr = (const Elf64_Shdr *)(base + ehdr->e_shoff);

    /* Section header string table */
    if (ehdr->e_shstrndx == 0 || ehdr->e_shstrndx >= ehdr->e_shnum)
        crash_halt("kerlink: %s: invalid shstrndx\n", name);
    shstrtab = (const char *)(base + shdr[ehdr->e_shstrndx].sh_offset);

    kprintf("kerlink: %s: ET_REL, %d sections\n", name, ehdr->e_shnum);

    /* --- Phase 1: Allocate and copy SHF_ALLOC sections --- */

    sinfo = (struct section_info *)_scalloc(
        (unsigned)ehdr->e_shnum * sizeof(struct section_info));
    if (sinfo == NULL)
        crash_halt("kerlink: %s: failed to allocate section info\n", name);
    memset(sinfo, 0, (unsigned)ehdr->e_shnum * sizeof(struct section_info));

    /* First pass: compute total allocation size */
    size_t total_alloc = 0;
    for (i = 0; i < ehdr->e_shnum; i++) {
        if (!(shdr[i].sh_flags & SHF_ALLOC))
            continue;
        /* Align up */
        size_t align = shdr[i].sh_addralign;
        if (align > 1)
            total_alloc = (total_alloc + align - 1) & ~(align - 1);
        total_alloc += (size_t)shdr[i].sh_size;
    }

    if (total_alloc == 0)
        crash_halt("kerlink: %s: no SHF_ALLOC sections\n", name);

    uint8_t *load_base = (uint8_t *)_scalloc(total_alloc);
    if (load_base == NULL)
        crash_halt("kerlink: %s: failed to allocate %lu bytes\n",
                   name, (unsigned long)total_alloc);

    kprintf("kerlink: %s: allocated %lu bytes at %p\n",
            name, (unsigned long)total_alloc, load_base);

    /* Second pass: copy/zero each SHF_ALLOC section */
    size_t offset = 0;
    for (i = 0; i < ehdr->e_shnum; i++) {
        if (!(shdr[i].sh_flags & SHF_ALLOC))
            continue;

        size_t align = shdr[i].sh_addralign;
        if (align > 1)
            offset = (offset + align - 1) & ~(align - 1);

        uintptr_t addr = (uintptr_t)load_base + offset;
        sinfo[i].runtime_addr = addr;
        sinfo[i].size = (size_t)shdr[i].sh_size;

        if (shdr[i].sh_type == SHT_NOBITS) {
            /* .bss — zero fill */
            memset((void *)addr, 0, (size_t)shdr[i].sh_size);
        } else {
            /* PROGBITS — copy from ELF */
            memcpy((void *)addr,
                   base + shdr[i].sh_offset,
                   (size_t)shdr[i].sh_size);
        }

        const char *sname = shstrtab + shdr[i].sh_name;
        LOGF_D("kerlink:   [%2d] %-16s %p  %lu bytes\n",
               i, sname, (void *)addr, (unsigned long)shdr[i].sh_size);

        offset += (size_t)shdr[i].sh_size;
    }

    /* --- Phase 2: Resolve symbols --- */

    /* Find .symtab and its associated .strtab */
    const Elf64_Shdr *symtab_sh = NULL;
    const char *strtab = NULL;
    for (i = 0; i < ehdr->e_shnum; i++) {
        if (shdr[i].sh_type == SHT_SYMTAB) {
            symtab_sh = &shdr[i];
            if (shdr[i].sh_link < ehdr->e_shnum)
                strtab = (const char *)(base + shdr[shdr[i].sh_link].sh_offset);
            break;
        }
    }

    if (symtab_sh == NULL || strtab == NULL)
        crash_halt("kerlink: %s: no .symtab found\n", name);

    unsigned nsyms = (unsigned)(symtab_sh->sh_size / sizeof(Elf64_Sym));
    const Elf64_Sym *syms = (const Elf64_Sym *)(base + symtab_sh->sh_offset);

    /*
     * Build resolved symbol addresses.
     * sym_addrs[i] = resolved address for symbol i, or 0 if unresolved.
     * sym_resolved[i] = 1 if resolved, 0 if not.
     */
    uintptr_t *sym_addrs = (uintptr_t *)_scalloc(nsyms * sizeof(uintptr_t));
    uint8_t *sym_flags = (uint8_t *)_scalloc(nsyms);
    if (sym_addrs == NULL || sym_flags == NULL)
        crash_halt("kerlink: %s: failed to allocate symbol tables\n", name);
    memset(sym_addrs, 0, nsyms * sizeof(uintptr_t));
    memset(sym_flags, 0, nsyms);

    unsigned resolved = 0, unresolved = 0, total_ext = 0;
    unsigned unresolved_printed = 0;

    for (i = 0; i < (int)nsyms; i++) {
        const Elf64_Sym *sym = &syms[i];
        unsigned char stype = ELF64_ST_TYPE(sym->st_info);
        unsigned char sbind = ELF64_ST_BIND(sym->st_info);

        if (sym->st_shndx != SHN_UNDEF &&
            sym->st_shndx < ehdr->e_shnum) {
            /* Defined symbol: address = section base + st_value */
            if (sinfo[sym->st_shndx].runtime_addr != 0) {
                sym_addrs[i] = sinfo[sym->st_shndx].runtime_addr +
                               (uintptr_t)sym->st_value;
                sym_flags[i] = 1;
                resolved++;

                /*
                 * Weak override: if this defined symbol is STB_WEAK
                 * and ksymtab has a strong version, prefer the kernel's.
                 * This lets kernel kercalls.c override libc ecall stubs.
                 */
                if (sbind == STB_WEAK && sym->st_name != 0) {
                    const char *symname = strtab + sym->st_name;
                    uintptr_t kaddr = ksym_lookup(symname);
                    if (kaddr != 0) {
                        sym_addrs[i] = kaddr;
                        LOGF_D("kerlink: weak override: %s\n", symname);
                    }
                }
            } else if (stype == STT_SECTION) {
                /*
                 * Section symbol for a non-ALLOC section (e.g. debug).
                 * Mark as resolved with addr=0 to avoid false
                 * "unresolved" reports — relocations in debug sections
                 * are not applied anyway.
                 */
                sym_flags[i] = 1;
            }
        } else if (sym->st_shndx == SHN_ABS) {
            /* Absolute symbol */
            sym_addrs[i] = (uintptr_t)sym->st_value;
            sym_flags[i] = 1;
            resolved++;
        } else if (sym->st_shndx == SHN_UNDEF && sym->st_name != 0) {
            /* External: look up in ksymtab first, then shlib */
            const char *symname = strtab + sym->st_name;
            uintptr_t addr = ksym_lookup(symname);
            if (addr == 0)
                addr = shlib_lookup(symname);
            total_ext++;
            if (addr != 0) {
                sym_addrs[i] = addr;
                sym_flags[i] = 1;
                resolved++;
            } else {
                unresolved++;
                if (kopt.loglevel >= 2 ||
                    unresolved_printed < KERLINK_MAX_UNRESOLVED_PRINT) {
                    kprintf("kerlink: unresolved: %s\n", symname);
                    unresolved_printed++;
                }
            }
        }
        /* sym index 0 (STN_UNDEF) and FILE symbols are silently skipped */
    }

    if (kopt.loglevel < 2 && unresolved > KERLINK_MAX_UNRESOLVED_PRINT)
        kprintf("kerlink:   ... and %u more (use -vv to see all)\n",
                unresolved - KERLINK_MAX_UNRESOLVED_PRINT);

    kprintf("kerlink: %s: resolved %u/%u external symbols (%u unresolved)\n",
            name, resolved, resolved + unresolved, unresolved);

    if (unresolved > 0)
        crash_halt("kerlink: %s: %u unresolved symbol(s) -- system halted\n",
                   name, unresolved);

    /* --- Phase 3: Apply relocations --- */

    cpu_reloc_hi20_reset();
    unsigned relocs_applied = 0, relocs_skipped = 0, relocs_total = 0;

    for (i = 0; i < ehdr->e_shnum; i++) {
        if (shdr[i].sh_type != SHT_RELA)
            continue;

        /* sh_info points to the section being relocated */
        unsigned target_sec = shdr[i].sh_info;
        if (target_sec >= (unsigned)ehdr->e_shnum)
            continue;
        if (sinfo[target_sec].runtime_addr == 0)
            continue;  /* non-ALLOC section, skip */

        unsigned nrels = (unsigned)(shdr[i].sh_size / sizeof(Elf64_Rela));
        const Elf64_Rela *relas = (const Elf64_Rela *)(base + shdr[i].sh_offset);
        unsigned j;

        for (j = 0; j < nrels; j++) {
            const Elf64_Rela *rel = &relas[j];
            uint32_t sym_idx = ELF64_R_SYM(rel->r_info);
            uint32_t rtype = ELF64_R_TYPE(rel->r_info);

            uintptr_t S = (sym_idx < nsyms) ? sym_addrs[sym_idx] : 0;
            uintptr_t P = sinfo[target_sec].runtime_addr +
                          (uintptr_t)rel->r_offset;
            int is_resolved = (sym_idx < nsyms) ? sym_flags[sym_idx] : 0;

            relocs_total++;
            int rc = cpu_apply_reloc(rel, rtype, S, P, is_resolved, name);
            if (rc > 0)
                relocs_applied++;
            else
                relocs_skipped++;
        }
    }

    kprintf("kerlink: %s: applied %u/%u relocations (%u skipped)\n",
            name, relocs_applied, relocs_total, relocs_skipped);

    cpu_icache_sync();

    /* --- Phase 4: Find entry point symbol --- */

    char entry_name[64];
    make_entry_name(name, entry_name, sizeof(entry_name));

    uintptr_t entry = 0;
    for (i = 0; i < (int)nsyms; i++) {
        if (syms[i].st_name == 0 || !sym_flags[i])
            continue;
        if (ELF64_ST_BIND(syms[i].st_info) != STB_GLOBAL)
            continue;
        if (strcmp(strtab + syms[i].st_name, entry_name) == 0) {
            entry = sym_addrs[i];
            break;
        }
    }

    kprintf("kerlink: %s: link complete, entry %s=%p\n",
            name, entry_name, (void *)entry);

    _sfree(sinfo, (unsigned)ehdr->e_shnum * sizeof(struct section_info));
    _sfree(sym_addrs, nsyms * sizeof(uintptr_t));
    _sfree(sym_flags, nsyms);
    return entry;
}
