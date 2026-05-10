/*
 * QRV-OS libc — malloc/free/calloc/realloc wrappers
 *
 * Thin wrappers around the FreeBSD-derived __crt_* allocator.
 * This keeps the POSIX namespace separate from the allocator internals.
 */

#include <stddef.h>
#include "rtld_malloc.h"

void *malloc(size_t size)
{
    return __crt_malloc(size);
}

void free(void *ptr)
{
    __crt_free(ptr);
}

void *calloc(size_t nmemb, size_t size)
{
    return __crt_calloc(nmemb, size);
}

void *realloc(void *ptr, size_t size)
{
    return __crt_realloc(ptr, size);
}
