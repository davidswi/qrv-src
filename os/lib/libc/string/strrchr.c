/* SPDX-License-Identifier: BSD-3-Clause */
#include <stddef.h>
#include <string.h>

char *strrchr(const char *p, int ch)
{
    char *save;
    char c;

    c = (char) ch;
    for (save = NULL;; ++p) {
        if (*p == c)
            save = (char *) p;
        if (*p == '\0')
            return save;
    }
    /* NOTREACHED */
}

__weak_reference(strrchr, rindex);
