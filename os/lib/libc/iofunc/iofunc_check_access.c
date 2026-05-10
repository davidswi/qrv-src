/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <sys/iofunc.h>

int iofunc_check_access(resmgr_context_t *ctp, const iofunc_attr_t *attr,
                        mode_t check, const struct _client_info *info)
{
    mode_t                      mode;

    // Must supply an info entry
    if (!info) {
        return ENOSYS;
    }

    // Root can do anything
    if (info->cred.euid == 0) {
        return EOK;
    }

    // Check for matching owner
    if ((check & S_ISUID) && info->cred.euid == attr->uid) {
        return EOK;
    }

    // Check for matching group
    if (check & S_ISGID) {
        unsigned                        n;

        if (info->cred.egid == attr->gid) {
            return EOK;
        }

        for (n = 0; n < info->cred.ngroups; n++) {
            if (info->cred.grouplist[n] == attr->gid) {
                return EOK;
            }
        }
    }

    // If not checking read/write/exec perms, return error
    if ((check &=  S_IRWXU) == 0) {
        return EPERM;
    }

    if (info->cred.euid == attr->uid) {
        mode = attr->mode;
    } else if (info->cred.egid == attr->gid) {
        mode = attr->mode << 3;
    } else {
        unsigned                        n;

        mode = attr->mode << 6;
        for (n = 0; n < info->cred.ngroups; n++) {
            if (info->cred.grouplist[n] == attr->gid) {
                mode = attr->mode << 3;
                break;
            }
        }
    }

    // Check if all permissions are true
    if ((mode & check) != check) {
        return EACCES;
    }

    return EOK;
}
