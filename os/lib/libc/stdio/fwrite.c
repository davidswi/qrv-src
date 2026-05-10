/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1990, 1993
 *  The Regents of the University of California.  All rights reserved.
 */

#include <stdio.h>
#include "local.h"
#include "fvwrite.h"

size_t
fwrite(const void *__restrict buf, size_t size, size_t count,
    FILE *__restrict fp)
{
    size_t n;
    struct __suio uio;
    struct __siov iov;

    if ((n = count * size) == 0)
        return 0;

    iov.iov_base = (void *)buf;
    iov.iov_len = n;
    uio.uio_iov = &iov;
    uio.uio_iovcnt = 1;
    uio.uio_resid = n;

    ORIENT(fp, -1);

    if (__sfvwrite(fp, &uio) != 0)
        return 0;
    return count;
}
