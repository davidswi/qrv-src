/*
 * modpkg_elf.h — ELF64 parsing for CPIO modules
 *
 * License: Apache 2.0
 */

#ifndef _MODPKG_ELF_H
#define _MODPKG_ELF_H

#include <stdint.h>
#include <stddef.h>
#include <sys/qrv_ident.h>

#define MODPKG_MAX_MODULES	8

/* Module descriptor */
struct modpkg_module {
    char        name[64];	/* filename from CPIO (copied) */
    uint16_t    type;		/* QRV_TYPE_* */
    uint8_t     is_static;	/* 1 = no PT_INTERP (statically linked) */
    uintptr_t   entry;		/* e_entry (or 0 for shlibs/qkx) */
    uintptr_t   load_base;	/* lowest PT_LOAD vaddr */
    size_t      load_size;	/* span from lowest to highest PT_LOAD */
    /* Sv39 fields (populated when MMU is on) */
    void       *pgdir;		/* user root page table (pagetable_t) */
    uintptr_t   user_sp;	/* initial user stack pointer */
};

/* Module table (populated by modpkg_load_modules) */
extern struct modpkg_module modpkg_modules[];
extern int modpkg_nmodules;

/*
 * Validate that `base` points to a valid ELF64 binary for this CPU.
 * Returns 1 on success, 0 on failure.
 */
int modpkg_elf_check(const void *base, size_t size);

/*
 * Find the .qrv section in the ELF and return a pointer to its contents.
 * Returns NULL if not found.
 */
const struct qrv_ident *modpkg_elf_find_qrv(const void *base, size_t size);

/*
 * "Load" an ELF64 binary from CPIO.  In bare-mode (MMU off) the
 * PT_LOAD segments are already accessible in physical memory.
 * For writable segments (.data/.bss), copies data to freshly allocated
 * memory so the CPIO original stays intact.
 *
 * Returns the entry point address, or 0 on failure.
 */
uintptr_t modpkg_elf_load(const void *base, size_t size, const char *name);

/*
 * Scan the CPIO archive, parse each file as ELF, and populate
 * the modpkg_modules[] table.
 */
void modpkg_load_modules(const uint8_t *cpio_base, size_t cpio_size);

/*
 * Find a loaded module by QRV type.  Returns NULL if not found.
 */
const struct modpkg_module *modpkg_find_module(uint16_t type);

#endif /* _MODPKG_ELF_H */
