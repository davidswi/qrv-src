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

#include <unistd.h>
#include <setjmp.h>
#include "externs.h"

extern jmp_buf *xfer_env;

/*
 * This routine is used to do memcpy between a kernel buffer and a user buffer
 * during short msg transfer. It will guranteed to return an error msg when the user
 * buffer can not be accessed.
 *
 */
int xfer_memcpy(void *dst, const void *src, size_t len)
{
    void *old_handler;
    register uint8_t *d;
    register const uint8_t *s;

    if (!(old_handler = (void *) GET_XFER_HANDLER())) {
        jmp_buf env;
        int status;

        /* Setup the jump buffer for all exiting of this function */
        xfer_env = &env;
        if ((status = xfer_setjmp(*xfer_env))) {
            return status;
        }
        SET_XFER_HANDLER(&xfer_src_handlers);
    }
    d = dst;
    s = src;
    while (len--) {
        *d++ = *s++;
    }
    SET_XFER_HANDLER(old_handler);
    return 0;
}

/*
 * This routine is used to do memcpy from a kernel buffer to a user buffer or iov set
 * during short msg transfer. It will guranteed to return an error msg when the user
 * buffer or iov set can not be accessed.
 *
 */
int xfer_cpy_diov(tThread * thpd, iov_t * dst, uint8_t * saddr, int dparts, size_t slen)
{
    jmp_buf env;
    int status;
    char *daddr;
    size_t dlen;


    /* Setup the jump buffer for all exiting of this function */
    xfer_env = &env;
    if ((status = xfer_setjmp(*xfer_env))) {
        return status;
    }

    if (dparts < 0) {
        if (!WR_PROBE_PTR(thpd, dst, -dparts)) {
            return XFER_DST_FAULT;
        }
        SET_XFER_HANDLER(&xfer_src_handlers);
        xfer_memcpy(dst, saddr, min_size(slen, (size_t)-dparts));
        SET_XFER_HANDLER(0);
        return 0;
    } else if (dparts == 0)
        return 0;

    SET_XFER_HANDLER(&xfer_dst_handlers);
    daddr = (char *) GETIOVBASE(dst);
    dlen = GETIOVLEN(dst);
    if (!WR_PROBE_PTR(thpd, daddr, dlen)) {
        return XFER_DST_FAULT;
    }

    SET_XFER_HANDLER(&xfer_src_handlers);

    /* Now we move the data. */
    if (slen <= dlen) {
        xfer_memcpy(daddr, saddr, slen);
    } else {
        // rare case
        while (1) {
            xfer_memcpy(daddr, saddr, dlen);
            if (--dparts == 0) {
                break;
            }
            saddr += dlen;
            slen -= dlen;
            ++dst;
            SET_XFER_HANDLER(&xfer_dst_handlers);
            daddr = (char *) GETIOVBASE(dst);
            dlen = GETIOVLEN(dst);
            if (!WR_PROBE_PTR(thpd, daddr, dlen)) {
                return XFER_DST_FAULT;
            }
            SET_XFER_HANDLER(&xfer_src_handlers);
            if (slen <= dlen) {
                xfer_memcpy(daddr, saddr, slen);
                break;
            }
        }
    }

    SET_XFER_HANDLER(0);
    return 0;
}
