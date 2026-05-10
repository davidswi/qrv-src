/* SPDX-License-Identifier: BSD-3-Clause */
#include <string.h>

#ifdef WEAK_STRCPY
__weak_reference(__strcpy, strcpy);
#endif

char *
#ifdef WEAK_STRCPY
 __strcpy
#else
 strcpy
#endif
 (char *__restrict to, const char *__restrict from) {
    char *save = to;

    for (; (*to = *from); ++from, ++to);
    return save;
}
