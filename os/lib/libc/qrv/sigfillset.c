/* SPDX-License-Identifier: LicenseRef-QNX-QCL-2.0 */

#include <signal.h>
#include <errno.h>

int sigfillset(sigset_t *set)
{
    set->bits[0] = set->bits[1] = ~0U;
    return 0;
}
