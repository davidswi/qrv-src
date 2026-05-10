/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */

#include <signal.h>
#include <errno.h>

int sigemptyset(sigset_t *set)
{
    set->bits[0] = set->bits[1] = 0;
    return 0;
}
