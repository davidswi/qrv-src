/*
 * QRV Operating System — Resource Database Manager (client)
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <errno.h>
#include <unistd.h>
#include <sys/qrv_core.h>
#include <sys/rsrcdbmgr.h>
#include <sys/rsrcdbmsg.h>
#include <sys/types.h>

#define RSRCDBMGR_MINOR_NUM RSRCDBMGR_TYPE_COUNT

int rsrcdbmgr_minor_detach(int major, int minor)
{
    dev_t dev;

    dev = makedev(0, major, minor);
    return rsrcdbmgr_devno_detach(dev, 0);
}

int rsrcdbmgr_devno_detach(dev_t devno, int flags)
{
    iov_t iovout[2], iovin[1];
    rsrc_cmd_t request;
    rsrc_minor_request_t data;

    request.i.type = RSRCDBMGR_RSRC_CMD;
    request.i.subtype = RSRCDBMGR_REQ_DETACH | RSRCDBMGR_MINOR_NUM;
    request.i.pid = 0;
    request.i.count = 1;
    request.i.nbytes = sizeof(data);

    data.major = major(devno);
    data.minor = minor(devno);
    data.flags = 0;
    data.name = NULL;

    SETIOV(&iovout[0], &request, sizeof(request));
    SETIOV(&iovout[1], &data, sizeof(data));
    SETIOV(&iovin[0], &data, sizeof(data));

    if (MsgSendv(RSRCDBMGR_COID, iovout, 2, iovin, 1) == -1) {
        return -1;
    }

    return EOK;
}
