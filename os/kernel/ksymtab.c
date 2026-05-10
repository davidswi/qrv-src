/*
 * ksymtab.c — Kernel symbol table lookup
 *
 * Binary search over the EXPORT_SYMBOL()-populated ksymtab.
 * The table is sorted alphabetically by the linker (SORT(.ksymtab.*)).
 *
 * License: Apache 2.0
 */

#include <string.h>
#include "ksymtab.h"

uintptr_t ksym_lookup(const char *name)
{
    int count = (int)(__ksymtab_end - __ksymtab_start);
    int lo = 0;
    int hi = count - 1;

    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int cmp = strcmp(name, __ksymtab_start[mid].name);
        if (cmp == 0)
            return __ksymtab_start[mid].addr;
        if (cmp < 0)
            hi = mid - 1;
        else
            lo = mid + 1;
    }

    return 0;
}
