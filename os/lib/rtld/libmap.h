/*
 * libmap.h — disabled for QRV-OS (no /etc/libmap.conf).
 *
 * All callers in rtld.c are guarded by `libmap_disable`, which is
 * always true.  These stubs exist only to satisfy the compiler.
 */

#ifndef LIBMAP_H
#define LIBMAP_H

#include <stddef.h>

static inline int lm_init(const char *s)
{
    (void) s;
    return 1;
}

static inline void lm_fini(void)
{
}

static inline char *lm_find(const char *a, const char *b)
{
    (void) a;
    (void) b;
    return NULL;
}

static inline char *lm_findn(const char *a, const char *b, const size_t n)
{
    (void) a;
    (void) b;
    (void) n;
    return NULL;
}

#endif
