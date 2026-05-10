/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <stdlib.h>

char *lltoa(long long value, char *buf, int radix)
{
    char *save = buf;
    unsigned long long uval;

    if (radix == 10 && value < 0) {
        *buf++ = '-';
        uval = (unsigned long long) -value;
    } else {
        uval = (unsigned long long) value;
    }
    return ulltoa(uval, buf, radix) ? save : 0;
}
