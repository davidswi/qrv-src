/*
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Copyright (c) 2019 The FreeBSD Foundation
 * Adapted for QRV-OS.
 */

#ifndef _QRV_RTLD_MALLOC_H
#define _QRV_RTLD_MALLOC_H

#include <stddef.h>

void *__crt_aligned_alloc_offset(size_t align, size_t size, size_t offset);
void *__crt_calloc(size_t num, size_t size);
void  __crt_free(void *cp);
void *__crt_malloc(size_t nbytes);
void *__crt_realloc(void *cp, size_t nbytes);

#endif
