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
#include <stdlib.h>
#include <string.h>
#include <sys/qrv_core.h>
#include <sys/rsrcdbmgr.h>
#include <sys/rsrcdbmsg.h>
#include <sys/types.h>

#define RSRCDBMGR_MINOR_NUM RSRCDBMGR_TYPE_COUNT

int rsrcdbmgr_minor_attach(int major, int minor_guess)
{
    dev_t ret;
    char buffer[20];

    itoa(major, buffer, 10);
    ret = rsrcdbmgr_devno_attach(buffer, minor_guess, 0);
    return (ret == (dev_t)-1) ? -1 : minor(ret);
}

dev_t rsrcdbmgr_devno_attach(const char *name, int minor_guess, int flags)
{
    iov_t iovout[3], iovin[1];
    rsrc_cmd_t request;
    rsrc_minor_request_t data;

    if (name && strchr(name, '/')) {
        errno = EINVAL;
        return (dev_t) - 1;
    }
    if (!name)
        name = " ";

    request.i.type = RSRCDBMGR_RSRC_CMD;
    request.i.subtype = RSRCDBMGR_REQ_ATTACH | RSRCDBMGR_MINOR_NUM;
    request.i.pid = 0;
    request.i.count = 1;
    request.i.nbytes = (uint32_t)(sizeof(data) + strlen(name) + 1);

    data.major = 0;
    data.minor = minor_guess;
    data.flags = flags;
    data.name = NULL;

    SETIOV(&iovout[0], &request, sizeof(request));
    SETIOV(&iovout[1], &data, sizeof(data));
    SETIOV(&iovout[2], name, strlen(name) + 1);
    SETIOV(&iovin[0], &data, sizeof(data));

    if (MsgSendv(RSRCDBMGR_COID, iovout, 3, iovin, 1) == -1) {
        return (dev_t) - 1;
    }

    return makedev(0, data.major, data.minor);
}
