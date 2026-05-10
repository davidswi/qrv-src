/*
 * QRV Operating System — Resource Database Manager (client)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <stddef.h>
#include <inttypes.h>
#include <sys/rsrcdbmgr.h>
#include <sys/rsrcdbmsg.h>

extern int _rsrcdbmgr_pack(void *header, size_t hbytes, size_t nbytes_off,
                           void *data, size_t dwidth, size_t noff,
                           unsigned nelm, void *reply, size_t rbytes);

int rsrcdbmgr_attach(rsrc_request_t *list, unsigned count)
{
    rsrc_cmd_t request;

    if (!list || !count) {
        errno = EINVAL;
        return -1;
    }

    request.i.type = RSRCDBMGR_RSRC_CMD;
    request.i.subtype = RSRCDBMGR_REQ_ATTACH;
    request.i.pid = 0;
    request.i.count = count;

    /* Quickly zero out the name if it isn't being used */
    for (unsigned i = 0; i < count; i++) {
        if (!(list[i].flags & RSRCDBMGR_FLAG_NAME)) {
            list[i].name = "";
        }
    }

    return _rsrcdbmgr_pack(&request, sizeof(request), offsetof(struct _rsrc_cmd, nbytes),
                           list, sizeof(*list), offsetof(rsrc_request_t, name), count,
                           list, count * sizeof(*list));
}
