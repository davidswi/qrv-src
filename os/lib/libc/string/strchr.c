/* SPDX-License-Identifier: MIT */
#include <string.h>

char *__strchrnul(const char *, int);

char *strchr(const char *s, int c)
{
    char *r = __strchrnul(s, c);
    return *(unsigned char *) r == (unsigned char) c ? r : NULL;
}

__weak_reference(strchr, index);
