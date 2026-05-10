/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <stdlib.h>


char *itoa(int value, char *buf, int radix)
{
    return ltoa(value, buf, radix);
}
