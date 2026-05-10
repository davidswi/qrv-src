/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <stdlib.h>
#include <errno.h>
#include <sys/iofunc.h>

iofunc_ocb_t *iofunc_ocb_calloc(resmgr_context_t *ctp, iofunc_attr_t *attr)
{
    iofunc_ocb_t *ocb;

    if (!(ocb = calloc(sizeof *ocb, 1))) {
        errno = ENFILE;
    }

    return ocb;
}

void iofunc_ocb_free(iofunc_ocb_t *ocb)
{
    free(ocb);
}
