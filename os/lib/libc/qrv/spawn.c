/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 */

#include <stdlib.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>
#include <alloca.h>
#include <spawn.h>
#include <pthread.h>
#include <sys/qrv_core.h>
#include <sys/procmsg.h>
#include <sys/netmgr.h>
#include <sys/mman.h>

extern char **environ;

pid_t
spawn(const char *path, int fd_count, const int fd_map[],
      const struct inheritance *inherit, char *const *argv, char *const *envp)
{
    proc_spawn_t msg;
    iov_t iov[6];
    char *const *arg;
    char *src;
    char *search;
    char *dst, *data;
    unsigned mmapped_len = 0;
    pid_t pid;
    int coid;

    msg.i.type = _PROC_SPAWN;
    msg.i.subtype = _PROC_SPAWN_START;

    search = 0;
    if (inherit) {
        msg.i.parms = *inherit;
        if (inherit->flags & SPAWN_SEARCH_PATH)
            search = getenv("PATH");
        if ((inherit->flags & SPAWN_SETND) && ND_NODE_CMP(inherit->nd, ND_LOCAL_NODE) != 0) {
            msg.i.subtype = _PROC_SPAWN_REMOTE;
        }
    } else {
        msg.i.parms.flags = 0;
    }

    msg.i.nbytes = msg.i.nargv = msg.i.narge = 0;
    if (argv) {
        for (arg = argv; *arg; msg.i.nbytes += strlen(*arg++) + 1, msg.i.nargv++);
    }
    if (!envp)
        envp = environ;
    if (envp) {
        for (arg = envp; *arg; msg.i.nbytes += strlen(*arg++) + 1, msg.i.narge++);
    }

    msg.i.nfds = (_Uint16t) fd_count;

    coid = PROCMGR_COID;
    if (msg.i.subtype == _PROC_SPAWN_REMOTE) {
        spawn_remote_t *premote;
        unsigned len = (unsigned) ((msg.i.nbytes + sizeof(int)) & ~(sizeof(int) - 1));

        data = alloca(len + SPAWN_REMOTE_MSGBUF_SIZE);
        if (data == NULL) {
            mmapped_len = len + SPAWN_REMOTE_MSGBUF_SIZE;
            data = mmap(NULL, mmapped_len, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, NOFD, 0);
            if (data == MAP_FAILED) {
                errno = ENOMEM;
                return -1;
            }
        }
        dst = data;
        premote = (spawn_remote_t *) (data + len);
        SETIOV(iov + 0, &msg.i, sizeof msg.i);
        SETIOV(iov + 1, fd_map, (size_t) fd_count * sizeof fd_map[0]);
        SETIOV(iov + 2, &msg.i, sizeof msg.i);
        SETIOV(iov + 3, premote, SPAWN_REMOTE_MSGBUF_SIZE);
        if (MsgSendvnc(coid, iov + 0, 2, iov + 2, 2) == -1) {
            pid = -1;
            goto fail1;
        }
        if ((coid = ConnectAttach(premote->nd, premote->pid,
                                  (int) premote->chid, QRV_SIDE_CHANNEL, 0)) == -1) {
            pid = -1;
            goto fail1;
        }
        SETIOV(iov + 5, (char *) premote + sizeof(*premote), premote->size);
        msg.i.subtype = _PROC_SPAWN_START;
    } else {
        data = alloca(msg.i.nbytes);
        if (data == NULL) {
            mmapped_len = (unsigned) msg.i.nbytes;
            data = mmap(NULL, mmapped_len, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, NOFD, 0);
            if (data == MAP_FAILED) {
                errno = ENOMEM;
                return -1;
            }
        }
        dst = data;
        SETIOV(iov + 5, data, 0);
    }

    if (argv) {
        for (arg = argv; (src = *arg); arg++) {
            while ((*dst++ = *src++));
        }
    }

    if (envp) {
        for (arg = envp; (src = *arg); arg++) {
            while ((*dst++ = *src++));
        }
    }

    SETIOV(iov + 0, &msg.i, sizeof msg.i);
    SETIOV(iov + 1, fd_map, (size_t) fd_count * sizeof fd_map[0]);
    msg.i.searchlen = (_Uint16t) (search ? strlen(search) + 1 : 0);
    SETIOV(iov + 2, search, msg.i.searchlen);
    msg.i.pathlen = (_Uint16t) (strlen(path) + 1);
    SETIOV(iov + 3, path, msg.i.pathlen);
    SETIOV(iov + 4, data, msg.i.nbytes);

    pid = MsgSendvnc(coid, iov + 0, 6, 0, 0);

    if (coid != PROCMGR_COID)
        ConnectDetach(coid);

  fail1:
    if (mmapped_len != 0)
        munmap(data, mmapped_len);
    return pid;
}
