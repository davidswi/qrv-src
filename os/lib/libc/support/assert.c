/*
 * __assert_fail — called by assert() macro on failure.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <stdlib.h>

void __assert_fail(const char *expr, const char *file,
                   unsigned line, const char *func)
{
    fprintf(stderr, "ASSERT FAILED: %s (%s:%u, %s)\n",
            expr, file, line, func);
    abort();
}
