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

#include "externs.h"
#include "procmgr_internal.h"


static int get_fdinfo(pid_t pid, _Uint32t nd, int base, int fdinfo_max,
                      struct _proc_spawn_fd_info *pfdinfo, int nfds, int *pfd, int flags)
{
    struct _server_info sinfo;
    int max = fdinfo_max;
    int fd;

    DBGOUT("get_fdinfo: pid=%d nd=%d base=%d max=%d nfds=%d flags=0x%x\n",
            pid, nd, base, fdinfo_max, nfds, flags);

    if (nfds != 0) {
        /* given fd list */
        for (; nfds-- && max > 0; pfd++, base++) {
            if ((fd = *pfd) != SPAWN_FDCLOSED) {
                DBGOUT("get_fdinfo: list fd=%d ConnectServerInfo(pid=%d)...\n", fd, pid);
                if (ConnectServerInfo(pid, fd, &sinfo) != fd || (sinfo.flags & QRV_FLG_COF_DEAD)) {
                    errno = EBADF;
                    return -1;
                }

                pfdinfo->fd = base;
                if (proc_thread_pool_reserve() != 0) {
                    errno = EAGAIN;
                    return -1;
                }
                /* the node descriptor of the server as viewed by the client */
                if ((pfdinfo->nd = netmgr_remote_nd(nd, sinfo.nd)) == (unsigned) -1) {
                    proc_thread_pool_reserve_done();
                    return -1;
                }
                if ((pfdinfo->srcnd = netmgr_remote_nd(sinfo.nd, ND_LOCAL_NODE)) == (unsigned) -1) {
                    proc_thread_pool_reserve_done();
                    return -1;
                }
                proc_thread_pool_reserve_done();
                pfdinfo->pid = sinfo.pid;
                pfdinfo->chid = sinfo.chid;
                pfdinfo->scoid = sinfo.scoid;
                pfdinfo->coid = sinfo.coid;
                pfdinfo++;
                max--;
            }
        }
    } else {
        DBGOUT("get_fdinfo: scanning fds for pid=%d from base=%d\n", pid, base);
        while (ConnectServerInfo(pid, base, &sinfo) != -1 && !((unsigned)sinfo.coid & QRV_SIDE_CHANNEL)) {
            DBGOUT("get_fdinfo: found fd=%d coid=%d pid=%d chid=%d scoid=0x%x flags=0x%x\n",
                    base, sinfo.coid, sinfo.pid, sinfo.chid, sinfo.scoid, sinfo.flags);
            if (!
                ((sinfo.flags & QRV_FLG_COF_DEAD)
                 || ((sinfo.flags & QRV_FLG_COF_CLOEXEC) && (flags & _PROC_SPAWN_FD_NOCLOEXC)))) {
                pfdinfo->fd = sinfo.coid;
                if (proc_thread_pool_reserve() != 0) {
                    errno = EAGAIN;
                    return -1;
                }
                /* the node descriptor of the server as viewed by the client */
                if ((pfdinfo->nd = netmgr_remote_nd(nd, sinfo.nd)) == (unsigned) -1) {
                    proc_thread_pool_reserve_done();
                    return -1;
                }
                if ((pfdinfo->srcnd = netmgr_remote_nd(sinfo.nd, ND_LOCAL_NODE)) == (unsigned) -1) {
                    proc_thread_pool_reserve_done();
                    return -1;
                }
                proc_thread_pool_reserve_done();
                pfdinfo->pid = sinfo.pid;
                pfdinfo->chid = sinfo.chid;
                pfdinfo->coid = sinfo.coid;
                pfdinfo->scoid = sinfo.scoid;
                pfdinfo++;
                if (--max <= 0) {
                    break;
                }
            }
            base = sinfo.coid + 1;
        }
    }

    return fdinfo_max - max;
}

int procmgr_spawn(resmgr_context_t * ctp, void *vmsg)
{
    struct loader_context *lcp;
    struct _thread_attr attr;
    int status;
    tProcess *prp;
    unsigned msgsize;
    pid_t ppid = ctp->info.pid;
    DBGOUT("procmgr_spawn: ENTER subtype=%d ppid=%d\n",
           ((proc_spawn_t *)vmsg)->i.subtype, ppid);
    union msg_s {
        proc_spawn_t spawn;
        proc_spawn_args_t spawn_args;
        proc_spawn_debug_t spawn_debug;
        proc_spawn_fd_t spawn_fd;
        proc_spawn_done_t spawn_done;
        proc_spawn_dir_t spawn_dir;
        proc_fork_t fork;
    } *msg = vmsg;

    /*
     * if remote spawn, need to use a local parent process
     */
    if (ND_NODE_CMP(ctp->info.nd, ND_LOCAL_NODE) != 0) {
        ppid = pathmgr_netmgr_pid();
        if (ppid == 0) {
            ppid = SYSMGR_PID;
        }
    }

    if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
        ENDIAN_SWAP16(&msg->spawn.i.subtype);
        switch (msg->spawn.i.subtype) {
        case _PROC_SPAWN_START:
            ENDIAN_SWAP16(&msg->spawn.i.searchlen);
            ENDIAN_SWAP16(&msg->spawn.i.pathlen);
            ENDIAN_SWAP32(&msg->spawn.i.parms.flags);
            ENDIAN_SWAP32(&msg->spawn.i.parms.pgroup);
            ENDIAN_SWAP32(&msg->spawn.i.parms.sigmask.bits[0]);
            ENDIAN_SWAP32(&msg->spawn.i.parms.sigmask.bits[1]);
            ENDIAN_SWAP32(&msg->spawn.i.parms.sigdefault.bits[0]);
            ENDIAN_SWAP32(&msg->spawn.i.parms.sigdefault.bits[1]);
            ENDIAN_SWAP32(&msg->spawn.i.parms.sigignore.bits[0]);
            ENDIAN_SWAP32(&msg->spawn.i.parms.sigignore.bits[1]);
            ENDIAN_SWAP32(&msg->spawn.i.parms.stack_max);
            ENDIAN_SWAP32(&msg->spawn.i.parms.policy);
            ENDIAN_SWAP32(&msg->spawn.i.parms.nd);
            ENDIAN_SWAP32(&msg->spawn.i.parms.runmask);
            ENDIAN_SWAP32(&msg->spawn.i.parms.param.sched_priority);
            ENDIAN_SWAP32(&msg->spawn.i.parms.param.sched_curpriority);
            ENDIAN_SWAP16(&msg->spawn.i.nfds);
            ENDIAN_SWAP16(&msg->spawn.i.nargv);
            ENDIAN_SWAP16(&msg->spawn.i.narge);
            ENDIAN_SWAP32(&msg->spawn.i.nbytes);
            break;
        case _PROC_SPAWN_FD:
            ENDIAN_SWAP16(&msg->spawn_fd.i.flags);
            ENDIAN_SWAP16(&msg->spawn_fd.i.nfds);
            ENDIAN_SWAP32(&msg->spawn_fd.i.base);
            ENDIAN_SWAP32(&msg->spawn_fd.i.ppid);
            break;
        default:
            return EENDIAN;
        }
    }

    switch (msg->spawn.i.subtype) {
    case _PROC_SPAWN_START:
        {
            size_t off, len;

            off = sizeof(struct _proc_spawn)
                + (unsigned)msg->spawn.i.searchlen
                + (unsigned)msg->spawn.i.pathlen
                + (unsigned)msg->spawn.i.nfds * sizeof(int32_t)
                + msg->spawn.i.nbytes;
            msgsize = (unsigned)off;

            /* most time one msg can hold full args */
            if (msgsize > sizeof(lcp->msg)) {
                msgsize -= (unsigned)msg->spawn.i.nbytes;
                if (msgsize < sizeof(lcp->msg)) {
                    msgsize = (unsigned)sizeof(lcp->msg);
                }
            }

            len = 0;            /* to get rid of a warning */
            if (ND_NODE_CMP(ctp->info.nd, ND_LOCAL_NODE) != 0) {
                /* remote spawn, need extra buffer */
                if ((size_t)ctp->info.srcmsglen > off + SPAWN_REMOTE_REMOTEBUF_SIZE) {
                    return EINVAL;
                }
                /* make the length int32 aligned */
                msgsize = (unsigned)((msgsize + sizeof(_Int32t) - 1) & ~(sizeof(_Int32t) - 1));
                msgsize += (unsigned)(len = (size_t)ctp->info.srcmsglen - off);
            }

            if (!
                (lcp =
                 procmgr_context_alloc(msgsize,
                                       LC_SPAWN | (((ctp->info.flags & QRV_MI_ENDIAN_DIFF)) ?
                                                   LC_CROSS_ENDIAN : 0)))) {
                return ENOMEM;
            }

            lcp->ctx.flags = msg->spawn.i.parms.flags;
            lcp->ctx.pnode = ctp->info.nd;
            ppid = lcp->ctx.ppid = ctp->info.pid;
            if (ND_NODE_CMP(lcp->ctx.pnode, ND_LOCAL_NODE) != 0) {

                /* set ppid to netmgr's pid in network spawn case */
                ppid = pathmgr_netmgr_pid();
                if (ppid == 0) {
                    ppid = SYSMGR_PID;
                }
                msgsize -= (unsigned)len;
                lcp->ctx.remote_off = msgsize;
                if (msgsize + len <= (size_t)ctp->info.msglen) {
                    memcpy((char *) &lcp->msg + lcp->ctx.remote_off, (char *) msg + off, len);
                } else {
                    (void) MsgRead(ctp->rcvid, (char *) &lcp->msg + lcp->ctx.remote_off, (int)len, (int)off);
                }
            }
            if (msgsize <= (unsigned)ctp->info.msglen) {
                memcpy(&lcp->msg, msg, msgsize);
            } else {
                memcpy(&lcp->msg, msg, (len = (size_t)ctp->info.msglen));
                (void) MsgRead(ctp->rcvid, (char *) &lcp->msg + len,
                               (int)(msgsize - len), (int)len);
            }
            lcp->ctx.rcvid = ctp->rcvid;

            /* Signal mask inheritance removed — signals eliminated */
            memset(&lcp->ctx.mask, 0, sizeof(lcp->ctx.mask));

            proc_wlock_adp(sysmgr_prp);
            prp = lcp->ctx.process = ProcessCreate(ppid, lcp);
            proc_unlock_adp(sysmgr_prp);
            if (prp == (void *) -1) {
                procmgr_context_free(lcp);
                return errno;
            }
            if (ND_NODE_CMP(lcp->ctx.pnode, ND_LOCAL_NODE) != 0) {
                struct _client_info info;

                // network spawn case
                ConnectClientInfo(ctp->info.scoid, &info, NGROUPS_MAX);
                info.cred.sgid = info.cred.egid;
                info.cred.suid = 0; // will be set by the loader
                CredSet(prp->pid, &info.cred);
            }

            lcp->ctx.pid = prp->pid;

            /* Signal default/ignore inheritance removed — signals eliminated */

            if ((prp = proc_lock_pid(ppid))) {
                lcp->ctx.process->root = pathmgr_node_clone(prp->root);
                lcp->ctx.process->cwd = pathmgr_node_clone(prp->cwd);

                proc_unlock(prp);
            }

            /* For remote spawn, "root directory" was generated on another node.
             * Check if it starts with the network path to the local node (e.g. "on -f")
             * and if it does remove it.  Do it here since netmgr_xxx() functions can't
             * be called by the loader thread while in loader_load (PR21182)
             */
            if (ND_NODE_CMP(lcp->ctx.pnode, ND_LOCAL_NODE) != 0) {
                proc_spawn_remote_t *premote;
                char *p0, *p1;

                premote = (proc_spawn_remote_t *) ((char *) &lcp->msg.spawn.i + lcp->ctx.remote_off);

                p0 = (char *) premote + sizeof(*premote);
                if (proc_thread_pool_reserve() != 0) {
                    return EAGAIN;
                }
                // Test whether the root directory is local.
                if (netmgr_strtond(p0, &p1) == ND_LOCAL_NODE) {
                    // It is local.  Strip the network identifier off the root path.
                    size_t lenp1 = strlen(p1);
                    if (lenp1 == 0) {
                        // There's nothing after the network identifier, so root is "/".
                        p0[0] = '/';
                        p0[1] = '\0';
                    } else {
                        // Copy everything after the network name to the start of premote->root
                        memmove(p0, p1 - 1,
                                min(lenp1, (size_t)premote->root_len));
                    }
                }
                proc_thread_pool_reserve_done();
            }


            procmgr_thread_attr(&attr, lcp, ctp);
            if (msg->spawn.i.parms.flags & SPAWN_EXPLICIT_SCHED) {
                memcpy(&attr.sched_param, &msg->spawn.i.parms.param, sizeof attr.sched_param);
                if (msg->spawn.i.parms.policy != SCHED_NOCHANGE) {
                    attr.policy = msg->spawn.i.parms.policy;
                }
            }

            prp = lcp->ctx.process;
            DBGOUT("procmgr_spawn: SPAWN_START pid=%d loader=%p lcp=%p\n",
                   prp->pid, loader_load, lcp);
            if ((status = ThreadCreate_r(prp->pid, loader_load, lcp, &attr)) < 0) {
                // Turn terming flag on, we're not doing a thread_destroy
                prp->flags |= QRV_FLG_PROC_TERMING;
                (void) MsgSendPulse_r(PROCMGR_COID, attr.sched_param.sched_priority, PROC_CODE_TERM,
                                      prp->pid);
                return -status;
            }
            return _RESMGR_NOREPLY;
        }

    case _PROC_SPAWN_DEBUG: {
        void *ps_result = ProcessStartup(ctp->info.pid, 0);
        if (ctp->info.nd != ND_LOCAL_NODE || ps_result == NULL || ps_result == (void *) -1) {
            break;
        }
        if ((prp = proc_lock_pid(ctp->info.pid))) {
            size_t slen = strlen(msg->spawn_debug.i.name) + 1;
            if (prp->debug_name) {
                free(prp->debug_name);
            }
            if (!(prp->debug_name = malloc(slen))) {
                return proc_error(ENOMEM, prp);
            }
            memcpy(prp->debug_name, msg->spawn_debug.i.name, slen); // '\0' is guaranteed to be copied
            prp->base_addr = msg->spawn_debug.i.text_addr;
            memset(&prp->kdebug, 0x00, sizeof prp->kdebug);
            prp->kdebug.ptr = prp;
            prp->kdebug.type = KDEBUG_TYPE_PROCESS;
            prp->kdebug.text_addr = msg->spawn_debug.i.text_addr;
            prp->kdebug.text_size = msg->spawn_debug.i.text_size;
            prp->kdebug.text_reloc = msg->spawn_debug.i.text_reloc;
            prp->kdebug.data_addr = msg->spawn_debug.i.data_addr;
            prp->kdebug.data_size = msg->spawn_debug.i.data_size;
            prp->kdebug.data_reloc = msg->spawn_debug.i.data_reloc;

            (void) kdebug_attach(&prp->kdebug, 0);
            return proc_error(EOK, prp);
        }
        break;
    }

        /* In remote spawn, when the fd map is too big to be passed at one shot
           by remote spawn, the remote loader will send this msg to ask for more fd
           map. In local spawn, when fds are from another network node, the loader
           will send this message to get fdinfo. */
    case _PROC_SPAWN_FD:{
            int nfds, max;

            DBGOUT("SPAWN_FD: msg.ppid=%d msg.nfds=%d msg.base=%d msg.flags=0x%x\n",
                    msg->spawn_fd.i.ppid, msg->spawn_fd.i.nfds,
                    msg->spawn_fd.i.base, msg->spawn_fd.i.flags);

            nfds = 0;
            max = msg->spawn_fd.i.nfds;
            ctp->iov[1].iov_base = (char *) &msg->spawn_fd.i + sizeof msg->spawn_fd.i;
            if (msg->spawn_fd.i.flags & _PROC_SPAWN_FD_LIST) {
                nfds = max;
                ctp->iov[1].iov_base =
                    (char *) ctp->iov[1].iov_base + (unsigned)nfds * sizeof(_Int32t);
            }
            max =
                min(max,
                    (int)((ctp->msg_max_size -
                     ((uintptr_t) ctp->iov[1].iov_base -
                      (uintptr_t) & msg->spawn_fd)) / sizeof(struct _proc_spawn_fd_info)));
            nfds =
                get_fdinfo(msg->spawn_fd.i.ppid, ctp->info.nd, msg->spawn_fd.i.base, max,
                           ctp->iov[1].iov_base, nfds,
                           (int *) ((char *) &msg->spawn_fd + sizeof msg->spawn_fd.i),
                           msg->spawn_fd.i.flags);
            if (nfds == -1) {
                return errno;
            }
            msg->spawn_fd.o.flags = 0;
            if (nfds >= max) {
                msg->spawn_fd.o.flags = _PROC_SPAWN_FDREPLY_MORE;
            }
            msg->spawn_fd.o.nfds = (_Uint16t)nfds;

            ctp->iov[0].iov_base = (char *) & msg->spawn_fd.o;
            ctp->iov[0].iov_len = sizeof msg->spawn_fd.o;
            ctp->iov[1].iov_len = (unsigned)nfds * sizeof(struct _proc_spawn_fd_info);
            if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
                ENDIAN_SWAP16(&msg->spawn_fd.o.flags);
                ENDIAN_SWAP16(&msg->spawn_fd.o.nfds);
            }
            return _RESMGR_NPARTS(2);
        }

    case _PROC_SPAWN_REMOTE:{
            char *buff, *ptr, *p;
            spawn_remote_t remote;
            proc_spawn_remote_t remote2;
            struct inheritance *parms;
            size_t size;
            int len, max, nfds;

            parms = &msg->spawn.i.parms;
            if (!((parms->flags & SPAWN_SETND) && ND_NODE_CMP(parms->nd, ND_LOCAL_NODE) != 0)) {
                return EINVAL;
            }
            parms->flags |= (SPAWN_SETSID | SPAWN_TCSETPGROUP);

            ptr = buff = (char *) _smalloc(size = SPAWN_REMOTE_REMOTEBUF_SIZE - sizeof(remote2));
            if (ptr == NULL) {
                return ENOMEM;
            }
            remote.nd = parms->nd;
            remote.pid = PROCMGR_PID;
            remote.chid = PROCMGR_CHID;
            remote2.key = 0;

            /* get umask, root, cwd and params */
            /* Signal mask query removed — signals eliminated */

            if (!(parms->flags & SPAWN_EXPLICIT_SCHED)) {
                parms->flags |= SPAWN_EXPLICIT_SCHED;
                parms->policy = SchedGet(ctp->info.pid, ctp->info.tid, &parms->param);
            }

            if ((prp = proc_lock_pid(ctp->info.pid))) {
                /* Signal mask inheritance removed — signals eliminated */

                remote2.umask = prp->umask;

                max = 2 * PATH_MAX;
                len = pathmgr_node2fullpath(prp->root, ptr, max);
                if (len == -1) {
                    _sfree(buff, size);
                    return proc_error(errno, prp);
                } else if (len > max) {
                    _sfree(buff, size);
                    return proc_error(ENAMETOOLONG, prp);
                }

                if (proc_thread_pool_reserve() != 0) {
                    return proc_error(EAGAIN, prp);
                }
                if (netmgr_strtond(ptr, &p) != -1) {
                    p--;
                    if (netmgr_strtond(p, NULL) != -1) {
                        len = (int)(strlen(p) + 1);
                        STRLCPY(ptr, p, size);
                    }
                }
                proc_thread_pool_reserve_done();

                remote2.root_len = (_Uint16t)len;
                max -= len;
                ptr += len;
                len = pathmgr_node2fullpath(prp->cwd, ptr, max);
                if (len == -1) {
                    _sfree(buff, size);
                    return proc_error(errno, prp);
                } else if (len > max) {
                    _sfree(buff, size);
                    return proc_error(ENAMETOOLONG, prp);
                }

                proc_unlock(prp);
                remote2.cwd_len = (_Uint16t)len;
                ptr += len;
                /* make ptr int aligned */
                {
                    int align_off = (int)((uintptr_t) ptr & (sizeof(_Uint32t) - 1));
                    if (align_off) {
                        ptr += sizeof(_Uint32t) - (unsigned)align_off;
                        len += (int)sizeof(_Uint32t) - align_off;
                    }
                }
                max = (int)((size - (size_t)len) - (unsigned)remote2.root_len);
            } else {
                _sfree(buff, size);
                return ESRCH;
            }

            /* get fd array */
            max = max / (int) sizeof(struct _proc_spawn_fd_info);
            nfds =
                get_fdinfo(ctp->info.pid, parms->nd, 0, max, (struct _proc_spawn_fd_info *) ptr,
                           msg->spawn.i.nfds,
                           (int *) ((char *) &msg->spawn.i + sizeof msg->spawn.i), 0);
            if (nfds == -1) {
                _sfree(buff, size);
                return errno;
            }
            remote2.nfds = (_Uint16t)nfds;
            if (max > nfds) {
                remote2.flags |= _PROC_SPAWN_REMOTE_FLAGS_FDALLIN;
            }

            ctp->iov[0].iov_base = &msg->spawn.i;
            ctp->iov[0].iov_len = sizeof msg->spawn.i;
            ctp->iov[1].iov_base = &remote;
            ctp->iov[1].iov_len = sizeof remote;
            ctp->iov[2].iov_base = &remote2;
            ctp->iov[2].iov_len = sizeof remote2;
            ctp->iov[3].iov_base = buff;
            ctp->iov[3].iov_len =
                (size_t)(ptr + (unsigned)nfds * sizeof(struct _proc_spawn_fd_info) - buff);
            remote.size = (_Int32t)(ctp->iov[3].iov_len + sizeof remote2);
            if (ctp->info.flags & QRV_MI_ENDIAN_DIFF) {
                ENDIAN_SWAP32(&remote.nd);
                ENDIAN_SWAP32(&remote.pid);
                ENDIAN_SWAP32(&remote.chid);
                ENDIAN_SWAP32(&remote.size);
                ENDIAN_SWAP32(&remote2.key);
                ENDIAN_SWAP32(&remote2.umask);
                ENDIAN_SWAP16(&remote2.nfds);
                ENDIAN_SWAP16(&remote2.root_len);
                ENDIAN_SWAP16(&remote2.cwd_len);
                ENDIAN_SWAP16(&remote2.flags);
            }
            MsgReplyv(ctp->rcvid, EOK, &ctp->iov[0], 4);

            _sfree(buff, size);
            return _RESMGR_NOREPLY;
        }

    case _PROC_SPAWN_ARGS:
        if (ctp->info.nd == ND_LOCAL_NODE
            && (lcp = ProcessStartup(ctp->info.pid, 0)) != NULL
            && lcp != (void *) -1) {
            void *buff = &msg->spawn_args.i + sizeof msg->spawn_args.i;
            unsigned off = 0;
            unsigned len;

            while (msg->spawn_args.i.nbytes) {
                len = min(msg->spawn_args.i.nbytes, 512u);
                if (MsgRead(lcp->ctx.rcvid, buff, (int)len,
                            (int)msg->spawn_args.i.offset) == -1) {
                    return errno;
                }
                if (MsgWrite(ctp->rcvid, buff, (int)len, (int)off) == -1) {
                    return errno;
                }
                off += len;
                msg->spawn_args.i.offset += len;
                msg->spawn_args.i.nbytes -= len;
            }
            return EOK;
        }
        break;

    case _PROC_SPAWN_EXEC:
        DBGOUT("SPAWN_EXEC: pid=%d nd=%d\n", ctp->info.pid, ctp->info.nd);
        if (ctp->info.nd != ND_LOCAL_NODE) {
            DBGOUT("SPAWN_EXEC: non-local nd=%d, breaking\n", ctp->info.nd);
            break;
        }
        lcp = ProcessStartup(ctp->info.pid, 0);
        DBGOUT("SPAWN_EXEC: ProcessStartup(%d) returned %p\n",
                ctp->info.pid, lcp);
        if (lcp == NULL || lcp == (void *) -1) {
            DBGOUT("SPAWN_EXEC: ProcessStartup FAILED\n");
            break;
        }
        DBGOUT("SPAWN_EXEC: lcp=%p state=0x%x flags=0x%lx ppid=%d rcvid=%d\n",
                lcp, lcp->ctx.state, lcp->ctx.flags, lcp->ctx.ppid, lcp->ctx.rcvid);
        lcp->ctx.state = LC_EXEC_SWAP;
        if (lcp->ctx.flags & SPAWN_NOZOMBIE) {
            tProcess *zprp;
            DBGOUT("SPAWN_EXEC: NOZOMBIE path, ppid=%d\n", lcp->ctx.ppid);
            zprp = proc_lock_pid(lcp->ctx.ppid);
            if (zprp) {
                procmgr_nozombie(zprp, EOK);
                proc_unlock(zprp);
            }
        }
        {
            int rcvid = lcp->ctx.rcvid;

            DBGOUT("SPAWN_EXEC: calling ProcessExec lcp=%p rcvid=%d ctp->rcvid=%d ppid=%d\n",
                    lcp, rcvid, ctp->rcvid, lcp->ctx.ppid);
            if (ProcessExec(lcp, &lcp->ctx.rcvid, ctp->rcvid, lcp->ctx.ppid) == -1) {
                MsgError(ctp->rcvid, errno);
                return _RESMGR_NOREPLY;
            }

            MsgError(rcvid, EOK);
        }
        return _RESMGR_NOREPLY;

    case _PROC_SPAWN_DONE:
        LOGF_T("procmgr_spawn: SPAWN_DONE from pid=%d\n", ctp->info.pid);
        if (ctp->info.nd != ND_LOCAL_NODE) {
            break;
        }
        ProcessBind(ctp->info.pid);
        lcp = ProcessStartup(ctp->info.pid, 1);
        ProcessBind(0);
        if (lcp == NULL || lcp == (void *) -1) {
            break;
        }
        /* SignalProcmask removed — signals eliminated */
        if (((lcp->ctx.state & LC_STATE_MASK) != LC_FORK) || (lcp->ctx.flags & _FORK_ASPACE)) {
            MsgReplyv(lcp->ctx.rcvid, ctp->info.pid, 0, 0);
        }
        procmgr_context_free(lcp);
        return EOK;

    default:
        break;
    }
    return ENOSYS;
}

struct loader_context *procmgr_exec(resmgr_context_t * ctp, void *msg, tProcess * prp)
{
    tProcess *child = NULL;
    struct loader_context *lcp = prp->lcp;
    struct sched_param params;

    // Need to access child through lcp->ctx.pid, lcp->ctx.process may be invalid
    if (MsgInfo(lcp->ctx.rcvid, &ctp->info) == -1 || !prp->child
        || (prp->pid != lcp->ctx.ppid) || !(child = proc_lock_pid(lcp->ctx.pid))
        || (child->parent != prp) || (child->flags & (QRV_FLG_PROC_TERMING | QRV_FLG_PROC_ZOMBIE))) {
        // Child started terming or is gone; don't try to swap
        // Need to term again without LC_EXEC_SWAP set
        lcp->ctx.state = LC_TERM;
        prp->flags |= QRV_FLG_PROC_TERMING;
        (void) MsgSendPulse_r(PROCMGR_COID, -1, PROC_CODE_TERM, prp->pid);
        if (child) {
            proc_unlock(child);
        }
        if (ctp->info.pid == lcp->ctx.pid) {
            MsgReplyv(lcp->ctx.rcvid, 0, 0, 0);
        } else {
            // no reply
        }
        return NULL;            // Still need loader context
    } else {

        if (child->lcp)
            crash();
        prp->lcp = NULL;
        child->lcp = lcp;

        //Run the termination thread at a slightly higher priority than
        //that of the child. This way the termination will complete
        //before the child begins to run - gets the loader context
        //and such released. All in all, saves on system resources.
        params.sched_priority = child->process_priority + 1;
        (void) SchedSet(0, 0, SCHED_NOCHANGE, &params);

        (void) ProcessSwap(prp, child);
        ProcessBind(child->pid);
        (void) ProcessStartup(child->pid, 1);
        ProcessBind(0);
        proc_unlock(child);
        MsgReplyv(lcp->ctx.rcvid, 0, 0, 0);
        return lcp;             // termer can get rid of loader context
    }
}
