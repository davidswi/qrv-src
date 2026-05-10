/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <stdlib.h>
#include <errno.h>

char *ulltoa(unsigned long long value, char *buf, int radix)
{
    char tmp[64 + 1];           /* Lowest radix is 2, so 64-bits plus a null */
    char *p1 = tmp, *p2;
    static const char xlat[] = "0123456789abcdefghijklmnopqrstuvwxyz";

    if (radix < 2 || radix > 36) {
        errno = EINVAL;
        return 0;
    }

    do {
        *p1++ = xlat[value % (unsigned) radix];
    } while ((value /= (unsigned) radix));

    for (p2 = buf; p1 != tmp; *p2++ = *--p1) {
        /* nothing to do */
    }
    *p2 = '\0';

    return buf;
}
