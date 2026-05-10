/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <share.h>
#include <sys/iofunc.h>
#include "iofunc.h"

int iofunc_unlink(resmgr_context_t *ctp, io_unlink_t *msg,
                  iofunc_attr_t *attr, iofunc_attr_t *dattr,
                  struct _client_info *info)
{
    struct _client_info         buff;
    int                         status;
    iofunc_mount_t              *mountp;

    // If no attr or dattr is not a directory there is a problem
    if (!attr || (dattr && !S_ISDIR(dattr->mode))) {
        return EBADFSYS;
    }

    // Get mount pointer
    mountp = attr->mount ? attr->mount : (dattr ? dattr->mount : 0);

    if (msg) {
        // Get client info if no info passed in
        if (!info && (status = iofunc_client_info(ctp, (int)msg->connect.ioflag,
                                                  info = &buff)) != EOK) {
            return status;
        }

        // Was it a "rmdir"?
        if (S_ISDIR(msg->connect.mode)) {
            // Only a directory can be removed with rmdir
            if (!S_ISDIR(attr->mode)) {
                return ENOTDIR;
            }

            // ".." is not allowed to be removed
            if (msg->connect.eflag & _IO_CONNECT_EFLAG_DOTDOT) {
                return EEXIST;
            }

            // "." is not allowed to be removed
            if (msg->connect.eflag & _IO_CONNECT_EFLAG_DOT) {
                return EINVAL;
            }

            // Directory must be empty (2 is itself and ".")
            if (attr->nlink > 2) {
                return ENOTEMPTY;
            }
        } else if (S_ISDIR(attr->mode)) {
            // Does file system allow unlink of directories?
            if (!mountp || (mountp->conf & IOFUNC_PC_LINK_DIR) == 0) {
                return EPERM;
            }

            // Only root can unlink a directory
            if ((status = iofunc_check_access(ctp, attr, 0, info)) != EOK) {
                return status;
            }
        }
    }

    if (!dattr || (dattr->mode & S_ISVTX)) {
        // If sticky is set on directory then owner of file or
        // owner of directory or write permission on file may remove.
        if (iofunc_check_access(ctp, attr, S_IWRITE, info) != EOK) {
            if (iofunc_check_access(ctp, attr, S_ISUID, info) != EOK) {
                if (!dattr ||
                    iofunc_check_access(ctp, dattr, S_ISUID, info) != EOK) {
                    return EPERM;
                }
            }
        }
    } else {
        // If not sticky, just need write permission on directory.
        if ((status = iofunc_check_access(ctp, dattr, S_IWRITE,
                                          info)) != EOK) {
            return status;
        }
    }

    // Would link count become invalid?
    if (attr->nlink < (S_ISDIR(attr->mode) ? 2 : 1)) {
        return EBADFSYS;
    }

    // Must be a writable file system
    if (mountp && (mountp->flags & _MOUNT_READONLY)) {
        return EROFS;
    }

    // We have permission, now do it
    if (dattr) {
        // If removing a directory decrement parent link count (for "..")
        if (S_ISDIR(attr->mode)) {
            if (dattr->nlink < 1) {
                return EBADFSYS;
            }
            dattr->nlink--;
            dattr->flags |= IOFUNC_ATTR_DIRTY_NLINK;
        }

        // mark parent time flags
        dattr->flags |= IOFUNC_ATTR_DIRTY_TIME | IOFUNC_ATTR_MTIME |
                         IOFUNC_ATTR_CTIME;
    }

    // decrement the link count
    attr->nlink--;
    if (S_ISDIR(attr->mode)) {
        // unlinking a directory implies unlinking "." so decrement again
        attr->nlink--;
    }

    // mark file time flags and link dirty
    attr->flags |= IOFUNC_ATTR_DIRTY_NLINK | IOFUNC_ATTR_DIRTY_TIME |
                    IOFUNC_ATTR_CTIME;

    return EOK;
}
