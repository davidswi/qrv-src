/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <stdlib.h>

#if 1
char *ltoa(long int value, char *buf, int radix)
{
    char *save = buf;
    unsigned long uval;

    if (radix == 10 && value < 0) {
        *buf++ = '-';
        uval = (unsigned long) -value;
    } else {
        uval = (unsigned long) value;
    }
    return ultoa(uval, buf, radix) ? save : 0;
}

#else

char *ltoa(long int value, char *buf, int radix)
{
    return lltoa(value, buf, radix);
}

#endif
