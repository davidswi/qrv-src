/*
 * ksymtab.h — Kernel symbol table for in-kernel ELF linker
 *
 * Symbols are exported via EXPORT_SYMBOL() placed at the bottom of
 * source files.  Each invocation emits a struct ksym into a uniquely-
 * named .ksymtab.NAME section; the linker script SORT()s them so the
 * table is alphabetically ordered for binary search.
 *
 * License: Apache 2.0
 */

#ifndef _KSYMTAB_H
#define _KSYMTAB_H

#include <stdint.h>

struct ksym {
    const char *name;
    uintptr_t   addr;
};

/*
 * EXPORT_SYMBOL — mark a kernel symbol as available to .qkx modules.
 *
 * Place at file scope, after the function/variable definition.
 * The __attribute__((used)) prevents --gc-sections from discarding
 * the ksymtab entry itself.
 */
#define EXPORT_SYMBOL(sym)                                          \
    static const char __ksymname_##sym[]                            \
        __attribute__((section(".rodata.ksymnames"))) = #sym;       \
    static const struct ksym __ksymtab_##sym                        \
        __attribute__((section(".ksymtab." #sym), used)) = {        \
            __ksymname_##sym, (uintptr_t)&sym                       \
        }

/* Linker-defined boundaries of the sorted .ksymtab section */
extern const struct ksym __ksymtab_start[], __ksymtab_end[];

/*
 * Look up a kernel symbol by name.
 * Returns the symbol address, or 0 if not found.
 * Uses binary search (ksymtab is sorted by name).
 */
uintptr_t ksym_lookup(const char *name);

#endif /* _KSYMTAB_H */
