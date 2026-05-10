/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/resmgr.h>

int iofunc_client_info(resmgr_context_t *ctp, int ioflag,
                       struct _client_info *info)
{
    int                 status;

    if ((status = ConnectClientInfo_r(ctp->info.scoid, info,
                                     NGROUPS_MAX)) != EOK) {
        return status;
    }
    if (ioflag & O_REALIDS) {
        uid_t               uid;
        gid_t               gid;

        uid = info->cred.ruid;
        info->cred.ruid = info->cred.euid;
        info->cred.euid = uid;
        gid = info->cred.rgid;
        info->cred.rgid = info->cred.egid;
        info->cred.egid = gid;
    }
    return EOK;
}
