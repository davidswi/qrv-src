/*
 * SPDX-License-Identifier: QNX-QCL-2.0
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Adapted for QRV-OS, 2026.  Reformatted to QRV K&R + 4-space style.
 */

#include <unistd.h>     /* determines whether _POSIX_SPAWN is defined or not */
#ifdef _POSIX_SPAWN

#include "posix_spawnattr.h"
#include "posix_spawn_file_actions.h"

#include <sys/stat.h>

extern char **environ;

static pthread_once_t posix_spawn_once = PTHREAD_ONCE_INIT;

/*
 * posix_spawn — POSIX-conforming entry point that packages the
 * arguments into a _PROC_POSIX_SPAWN message and sends it to
 * taskman (the QRV process manager).  taskman builds the new
 * process from there.
 *
 * The path must be absolute (start with '/'); use posix_spawnp()
 * if you want a $PATH search.
 *
 * Errors:
 *   EOK     - success.  *pid is set to the new pid.
 *   EINVAL  - bad path / malformed posix_spawnattr_t / file_actions.
 *   ENOENT  - relative path, or stat() of the path failed.
 *   ENOMEM  - couldn't allocate the message iov or the argenv staging buffer.
 *   EIO     - internal error in the libc spawnattr machinery.
 *
 * Adaptive Partitioning paths from upstream QNX have been removed —
 * QRV doesn't ship APS/APM.
 */
int
posix_spawn(pid_t *restrict pid, const char *restrict path,
            const posix_spawn_file_actions_t *file_actions,
            const posix_spawnattr_t *restrict attrp,
            char *const argv[restrict], char *const envp[restrict])
{
    proc_posixspawn_t msg;
    iov_t *iov;
    unsigned num_iovs = 0;
    char *const *arg;
    char *src;
    char *dst, *data;
    pid_t _pid;
    int coid;
    _posix_spawnattr_t *_attrp;
    _posix_spawn_file_actions_t *_factp = NULL;
    int r;
    unsigned factp_open_iovs = 0;
    struct stat dummy;

    if (pthread_once(&posix_spawn_once, posix_spawnattr_t_once_init) != EOK)
        return EIO;

    if (path == NULL || *path == '\0')
        return EINVAL;
    if (*path != '/')
        return ENOENT;
    if (stat(path, &dummy) == -1)
        return errno;
    if (pid == NULL)
        pid = &_pid;

    /*
     * Two cases want the default spawnattr: caller passed NULL, or
     * caller passed a valid-but-unmodified attr (no _setxxx calls).
     * In either case fall back to the default object.
     */
again:
    if (attrp == NULL)
        attrp = &default_posix_spawnattr_t;
    if (!valid_attrp(attrp))
        return EINVAL;
    if ((_attrp = get_attrp(*attrp, KEY_MASK)) == NULL) {
        if (attrp == &default_posix_spawnattr_t)
            return EIO;
        attrp = &default_posix_spawnattr_t;
        goto again;
    }

    if (file_actions != NULL) {
        _factp = get_factp(*file_actions, KEY_MASK);
        /* may be NULL for a valid but unset object — that's ok */
    }

    /*
     * QRV has no Adaptive Partitioning, so the partition tail of
     * _posix_spawnattr_t (present in upstream QNX) does not exist.
     * The on-the-wire attr blob is just sizeof(*_attrp).
     */
    msg.i.type = _PROC_POSIX_SPAWN;
    msg.i.subtype = _PROC_SPAWN_START;
    msg.i.pathlen = (uint16_t)(strlen(path) + 1);
    msg.i.attr_bytes = (uint32_t)sizeof(*_attrp);

    if ((iov = calloc(num_iovs = 6, sizeof(*iov))) == NULL)
        return ENOMEM;

    /* file actions */
    if (_factp != NULL) {
        unsigned i;
        msg.i.filact_bytes = (uint32_t)(sizeof(_factp->num_entries)
            + (_factp->num_entries * sizeof(_factp->action[0])));
        msg.i.filact_obytes = 0;
        for (i = 0; i < _factp->num_entries; i++) {
            if (_factp->action[i].type == posix_file_action_type_OPEN) {
                ++factp_open_iovs;
                if ((iov = realloc(iov, ++num_iovs * sizeof(*iov))) == NULL)
                    return ENOMEM;
                SETIOV(&iov[2 + factp_open_iovs],
                       _factp->action[i]._type.open,
                       _factp->action[i]._type.open->size);
                msg.i.filact_obytes += _factp->action[i]._type.open->size;
            }
        }
    } else {
        msg.i.filact_bytes = msg.i.filact_obytes = 0;
    }

    if ((_attrp->flags & SPAWN_SETND)
        && ND_NODE_CMP(_attrp->node, ND_LOCAL_NODE) != 0) {
        /* Remote spawn (across nodes) is not implemented in QRV. */
        free(iov);
        return ENOSYS;
    }

    msg.i.argenv_bytes = msg.i.nargv = msg.i.narge = 0;
    if (argv) {
        for (arg = argv; *arg; arg++) {
            msg.i.argenv_bytes += (uint32_t)(strlen(*arg) + 1);
            msg.i.nargv++;
        }
    }
    if (envp == NULL)
        envp = environ;
    if (envp) {
        for (arg = envp; *arg; arg++) {
            msg.i.argenv_bytes += (uint32_t)(strlen(*arg) + 1);
            msg.i.narge++;
        }
    }

    coid = PROCMGR_COID;

    if ((dst = data = malloc(msg.i.argenv_bytes ? msg.i.argenv_bytes : 1)) == NULL) {
        free(iov);
        return ENOMEM;
    }
    SETIOV(iov + 5 + factp_open_iovs, data, 0);     /* unused slot */

    if (argv) {
        for (arg = argv; (src = *arg); arg++)
            while ((*dst++ = *src++))
                ;
    }
    if (envp) {
        for (arg = envp; (src = *arg); arg++)
            while ((*dst++ = *src++))
                ;
    }

    SETIOV(iov + 0, &msg, sizeof msg);
    SETIOV(iov + 1, _attrp, msg.i.attr_bytes);
    SETIOV(iov + 2, _factp, msg.i.filact_bytes);
    SETIOV(iov + 3 + factp_open_iovs, path, msg.i.pathlen);
    SETIOV(iov + 4 + factp_open_iovs, data, msg.i.argenv_bytes);

    *pid = MsgSendvnc(coid, iov + 0, (int)num_iovs, 0, 0);
    r = (*pid == -1) ? errno : EOK;

    free(data);
    free(iov);
    return r;
}

#endif /* _POSIX_SPAWN */
