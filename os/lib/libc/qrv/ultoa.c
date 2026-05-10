/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <stdlib.h>
#include <errno.h>

#define FIXCONST

#if 0
char *ultoa(unsigned long int value, char *buf, int radix)
{
    char tmp[32 + 1];           /* Lowest radix is 2, so 32-bits plus a null */
    char *p1 = tmp, *p2;
    static const char FIXCONST xlat[] = "0123456789abcdefghijklmnopqrstuvwxyz";

    if (radix < 2 || radix > 36) {
        errno = EINVAL;
        return 0;
    }

    do {
        *p1++ = xlat[value % radix];
    } while (value /= radix);

    for (p2 = buf; p1 != tmp; *p2++ = *--p1);
    *p2 = '\0';

    return buf;
}
#else

char *ultoa(unsigned long int value, char *buf, int radix)
{
    return ulltoa(value, buf, radix);
}

#endif
