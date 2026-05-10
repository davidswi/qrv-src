/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */
#include <stdlib.h>


char *utoa(unsigned int value, char *buf, int radix)
{
    return ultoa(value, buf, radix);
}
