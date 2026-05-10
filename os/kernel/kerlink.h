/*
 * kerlink.h — In-kernel ELF linker for .qkx modules and shared libraries
 *
 * License: Apache 2.0
 */

#ifndef _KERLINK_H
#define _KERLINK_H

#include <stdint.h>
#include <stddef.h>

/*
 * Load and link a shared library (ET_DYN ELF image).
 *
 * Steps:
 *   1. Allocate memory, copy PT_LOAD segments
 *   2. Parse .dynsym/.dynstr from PT_DYNAMIC
 *   3. Resolve undefined symbols against ksymtab
 *   4. Apply dynamic relocations (RELATIVE, JUMP_SLOT, 64)
 *   5. Export defined symbols for use by subsequently loaded .qkx modules
 *
 * Must be called BEFORE kerlink_load_qkx() so that the shared library
 * symbols are available during .qkx linking.
 *
 * Returns 1 on success, 0 on failure.
 */
int kerlink_load_shlib(const void *elf_base, size_t elf_size,
                       const char *name);

/*
 * Load and link a .qkx kernel extension from an ET_REL ELF image.
 *
 * Steps:
 *   1. Validate ELF header (ELF64, ET_REL)
 *   2. Allocate memory, copy SHF_ALLOC sections
 *   3. Resolve symbols against ksymtab, then loaded shared libraries
 *   4. Apply CPU-specific relocations
 *   5. Look up entry point symbol (<basename>_main)
 *
 * Returns the entry point address on success, or 0 if the entry
 * symbol was not found.  Never returns on unresolved externals.
 */
uintptr_t kerlink_load_qkx(const void *elf_base, size_t elf_size,
                             const char *name);

#endif /* _KERLINK_H */
