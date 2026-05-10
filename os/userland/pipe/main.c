/*
 * Pipe resource manager.
 *
 * Original copyright:
 *     (c) 2007 QNX Software Systems. All Rights Reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

struct _iofunc_ocb;
#define RESMGR_OCB_T struct _iofunc_ocb
#define IOFUNC_OCB_T struct _iofunc_ocb
struct pipe;
#define RESMGR_HANDLE_T struct pipe

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <gulliver.h>
#include <pthread.h>
#include <share.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <devctl/dcmd_chr.h>
#include <sys/dispatch.h>
#include <sys/ftype.h>
#include <sys/iofunc.h>
#include <sys/iomsg.h>
#include <sys/netmgr.h>
#include <sys/procmgr.h>
#include <sys/qrv_core.h>
#include <sys/resmgr.h>
#include <sys/siginfo.h>
#include <sys/stat.h>

#define PIPE_NAME       "/dev/pipe"
#define PIPE_ATOMIC     ((size_t)max(PIPE_BUF, _POSIX_PIPE_BUF))
#define PIPE_SIZE       PIPE_ATOMIC
#define PIPE_STACKSIZE  (12 * 1024)

#define OCB2PIPE(_ocb)  (pipe_t *)((_ocb)->attr)
#define LOCK(_hdr)      iofunc_attr_lock(&((_hdr)->attr))
#define UNLOCK(_hdr)    iofunc_attr_unlock(&((_hdr)->attr))
#define TRYLOCK(_hdr)   iofunc_attr_trylock(&((_hdr)->attr))
#define ATTR_DESTROY    0x00010000

typedef struct blocked {
    int rcvid;
    int scoid;
    int coid;
    size_t offset;
    size_t size;
    size_t nbytes;
    struct blocked *link;
} blocked_t;

typedef struct pipe {
    iofunc_attr_t attr;
    iofunc_notify_t notify[IOFUNC_NOTIFY_OBAND - IOFUNC_NOTIFY_INPUT + 1];
    struct blocked *waiting[IOFUNC_NOTIFY_OBAND - IOFUNC_NOTIFY_INPUT + 1];
    char *name;
    int fd;
    dev_t devno;
    struct pipe *link;
    size_t rd;
    size_t wr;
    char *buffer;
} pipe_t;

void *Dispatch;
thread_pool_t *Pool;
iofunc_mount_t Mount;
pipe_t Pipes, Fifos;
resmgr_connect_funcs_t PipeConnectFuncs, FifoConnectFuncs;
resmgr_io_funcs_t PipeIoFuncs;
resmgr_attr_t ResmgrAttr;
thread_pool_attr_t PoolAttr;
pthread_attr_t ThreadAttr;
struct sigevent Event;
size_t BufferSize, AtomicSize;
int SelWrite1;
int NotifyCounts[IOFUNC_NOTIFY_OBAND - IOFUNC_NOTIFY_INPUT + 1];

/*
 * lookup_pipe() - find a pipe/fifo by unique dev/ino pair
 *
 * @head:    list head (Pipes or Fifos)
 * @dev:     device number
 * @ino:     inode number
 * @destroy: ATTR_DESTROY flag to match, or 0
 *
 * Returns the locked pipe, or NULL.
 */
pipe_t *lookup_pipe(pipe_t *head, dev_t dev, ino_t ino, int destroy)
{
    pipe_t *p;

    for (p = head->link; p != NULL; p = p->link) {
        if (p->devno == dev && p->attr.inode == ino) {
            iofunc_attr_lock(&p->attr);
            if ((p->attr.flags & ATTR_DESTROY) == destroy)
                break;
            iofunc_attr_unlock(&p->attr);
        }
    }
    return p;
}

/*
 * update_pipe() - flush dirty timestamps on a pipe/fifo
 *
 * @p:     pipe to update
 * @force: if nonzero, always call iofunc_time_update
 */
void update_pipe(pipe_t *p, int force)
{
    if (force)
        iofunc_time_update(&p->attr);
}

/*
 * create_pipe() - allocate a new pipe/fifo and add it to the list
 *
 * @head:  list head (Pipes or Fifos)
 * @name:  pathname (NULL for unnamed pipes, strdup'd for FIFOs)
 * @mode:  permission bits
 * @owner: client info for ownership (may be NULL)
 *
 * Returns the new pipe (locked), or NULL on failure.
 */
pipe_t *create_pipe(pipe_t *head, char *name, mode_t mode,
                    struct _client_info *owner)
{
    pipe_t *p;

    if ((p = malloc(sizeof(pipe_t))) != NULL) {
        if ((p->name = name) == NULL || (p->name = strdup(name)) != NULL) {
            if ((p->buffer = malloc(BufferSize)) != NULL) {
                iofunc_attr_init(&p->attr, S_IFIFO | (mode & S_IPERMS),
                                 &head->attr, owner);
                p->devno = head->attr.mount->dev;
                p->attr.inode = (uintptr_t)p;
                IOFUNC_NOTIFY_INIT(p->notify);
                p->fd = -1;
                p->waiting[IOFUNC_NOTIFY_INPUT] = NULL;
                p->waiting[IOFUNC_NOTIFY_OUTPUT] = NULL;
                p->waiting[IOFUNC_NOTIFY_OBAND] = NULL;
                p->rd = p->wr = 0;
                iofunc_attr_lock(&p->attr);
                LOCK(head);
                p->link = head->link;
                head->link = p;
                ++head->attr.nbytes;
                UNLOCK(head);
                return p;
            }
            free(p->name);
        }
        free(p);
    }
    return NULL;
}

/*
 * destroy_pipe() - release a pipe/fifo and remove it from the list
 *
 * @head:  list head (locked by caller)
 * @p:     pipe to destroy
 * @error: status to return
 *
 * Returns error.
 */
int destroy_pipe(pipe_t *head, pipe_t *p, int error)
{
    pipe_t **pp;

    LOCK(head);
    for (pp = &head->link; *pp != p; pp = &(*pp)->link) {
        if (*pp == NULL) {
            UNLOCK(head);
            return error;
        }
    }
    *pp = p->link;
    --head->attr.nbytes;
    UNLOCK(head);
    if (error == EOK)
        update_pipe(p, !0);
    if (p->fd != -1)
        close(p->fd);
    iofunc_notify_remove(NULL, p->notify);
    iofunc_attr_unlock(&p->attr);
    free(p->buffer);
    free(p->name);
    free(p);
    return error;
}

/*
 * acquire_pipe() - find or create a FIFO by name
 *
 * @head: list head (Fifos)
 * @name: pathname of the FIFO
 * @pipe: output — the found/created pipe (locked)
 *
 * Returns EOK on success, or an errno value.
 */
int acquire_pipe(pipe_t *head, char *name, pipe_t **pipe)
{
    pipe_t *p;
    int error;

    LOCK(head);
    if ((p = lookup_pipe(head, head->attr.mount->dev,
                         (ino_t)(uintptr_t)name, 0)) != NULL) {
        *pipe = p;
        error = EOK;
    } else if ((p = create_pipe(head, name, head->attr.mode, NULL)) != NULL) {
        *pipe = p;
        error = EOK;
    } else {
        error = ENOMEM;
    }
    UNLOCK(head);
    return error;
}

/*
 * release_pipe() - release a pipe/fifo, coordinating with concurrent lookups
 *
 * @p:     pipe to release
 * @error: status code
 */
void release_pipe(pipe_t *p, int error)
{
    pipe_t *head, *find;
    dev_t dev;
    ino_t ino;

    if (!S_ISFIFO(p->attr.mode) || p->attr.count != 0) {
        iofunc_attr_unlock(&p->attr);
    } else {
        head = (p->name != NULL) ? &Fifos : &Pipes;
        p->attr.flags |= ATTR_DESTROY;
        if (TRYLOCK(head) != EBUSY) {
            destroy_pipe(head, p, error);
        } else {
            dev = p->devno;
            ino = p->attr.inode;
            iofunc_attr_unlock(&p->attr);
            LOCK(head);
            find = lookup_pipe(head, dev, ino, ATTR_DESTROY);
            if (find != NULL) {
                if (find != p || p->attr.count != 0)
                    iofunc_attr_unlock(&find->attr);
                else
                    destroy_pipe(head, p, error);
            }
        }
        UNLOCK(head);
    }
}

/*
 * read_from_pipe() - transfer data from the pipe buffer to the client
 *
 * @pipe:   pipe to read from
 * @rcvid:  client's receive ID
 * @nbytes: maximum bytes to transfer
 * @offset: byte offset into the client's reply buffer
 *
 * Returns bytes transferred, or negative errno.
 */
ssize_t read_from_pipe(pipe_t *pipe, int rcvid, size_t nbytes,
                       size_t offset)
{
    iov_t iov[2];
    size_t avail, contig;
    int nparts;

    avail = min((size_t)pipe->attr.nbytes, nbytes);
    if ((contig = BufferSize - pipe->rd) >= avail) {
        nparts = 1;
        SETIOV(&iov[0], &pipe->buffer[pipe->rd], avail);
    } else {
        nparts = 2;
        SETIOV(&iov[0], &pipe->buffer[pipe->rd], contig);
        SETIOV(&iov[1], &pipe->buffer[0], avail - contig);
    }
    if (offset == 0 && avail == nbytes) {
        if (MsgReplyv(rcvid, (int)nbytes, iov, nparts) == -1)
            return -errno;
    } else {
        if (MsgWritev(rcvid, iov, nparts, (int)offset) == -1)
            return -errno;
    }
    pipe->rd = (pipe->rd + avail) % BufferSize;
    pipe->attr.nbytes -= (off_t)avail;
    pipe->attr.flags |= IOFUNC_ATTR_ATIME;
    return (ssize_t)avail;
}

/*
 * write_to_pipe() - transfer data from the client into the pipe buffer
 *
 * @pipe:   pipe to write to
 * @rcvid:  client's receive ID
 * @nbytes: maximum bytes to transfer
 * @offset: byte offset into the client's message
 * @ctp:    resmgr context (may be NULL for deferred writes)
 *
 * Returns bytes transferred, or negative errno.
 */
ssize_t write_to_pipe(pipe_t *pipe, int rcvid, size_t nbytes,
                      size_t offset, resmgr_context_t *ctp)
{
    iov_t iov[2];
    size_t room, contig;
    int nparts;

    room = min(BufferSize - (size_t)pipe->attr.nbytes, nbytes);
    if ((contig = BufferSize - pipe->wr) >= room) {
        nparts = 1;
        SETIOV(&iov[0], &pipe->buffer[pipe->wr], room);
    } else {
        nparts = 2;
        SETIOV(&iov[0], &pipe->buffer[pipe->wr], contig);
        SETIOV(&iov[1], &pipe->buffer[0], room - contig);
    }
    if (ctp != NULL && (size_t)ctp->size >= offset + room && nparts == 1) {
        memcpy(GETIOVBASE(&iov[0]),
               (char *)ctp->msg + offset, GETIOVLEN(&iov[0]));
    } else {
        if (MsgReadv(rcvid, iov, nparts, (int)offset) == -1)
            return -errno;
    }
    pipe->wr = (pipe->wr + room) % BufferSize;
    pipe->attr.nbytes += (off_t)room;
    pipe->attr.flags |= IOFUNC_ATTR_MTIME | IOFUNC_ATTR_CTIME;
    return (ssize_t)room;
}

/*
 * check_readers() - unblock any readers that can now be satisfied
 *
 * @pipe:  pipe to check
 * @trans: nonzero if this is a transition (data just arrived)
 */
void check_readers(pipe_t *pipe, int trans)
{
    blocked_t *b, **bb;
    size_t avail;
    ssize_t chunk;

    bb = &pipe->waiting[IOFUNC_NOTIFY_INPUT];
    while ((avail = (size_t)pipe->attr.nbytes) != 0 && (b = *bb) != NULL) {
        if ((chunk = read_from_pipe(pipe, b->rcvid, b->size, 0)) < 0)
            MsgError(b->rcvid, (int)-chunk);
        else if ((size_t)chunk != b->size)
            MsgReply(b->rcvid, (int)chunk, NULL, 0);
        *bb = b->link;
        free(b);
    }
    if (avail != 0 &&
        IOFUNC_NOTIFY_INPUT_CHECK(pipe->notify, avail, trans)) {
        iofunc_notify_trigger(pipe->notify, (int)avail,
                              IOFUNC_NOTIFY_INPUT);
    }
}

/*
 * check_writers() - unblock any writers that can now make progress
 *
 * @pipe: pipe to check
 */
void check_writers(pipe_t *pipe)
{
    blocked_t *b, **bb;
    size_t room;
    ssize_t chunk;

    bb = &pipe->waiting[IOFUNC_NOTIFY_OUTPUT];
    while ((room = BufferSize - (size_t)pipe->attr.nbytes) != 0 &&
           (b = *bb) != NULL) {
        if (b->size > AtomicSize || b->nbytes <= room) {
            chunk = write_to_pipe(pipe, b->rcvid, b->nbytes,
                                  b->offset, NULL);
            if (chunk < 0 && b->size != b->nbytes)
                chunk = (ssize_t)(b->nbytes = (b->size -= b->nbytes));
            if (chunk < 0 || !(b->nbytes -= (size_t)chunk)) {
                if (chunk < 0)
                    MsgError(b->rcvid, (int)-chunk);
                else
                    MsgReply(b->rcvid, (int)b->size, NULL, 0);
                *bb = b->link;
                free(b);
            } else {
                b->offset += (size_t)chunk;
                bb = &b->link;
            }
        } else {
            bb = &b->link;
        }
    }
    if (room != 0 &&
        IOFUNC_NOTIFY_OUTPUT_CHECK(pipe->notify, room)) {
        iofunc_notify_trigger(pipe->notify, (int)room,
                              IOFUNC_NOTIFY_OUTPUT);
    }
}

/*
 * block_client() - add a blocking entry for a client
 *
 * @blocked: pointer to list head
 * @ctp:     resmgr context
 * @offset:  byte offset into the message
 * @size:    total transfer size requested
 * @nbytes:  bytes remaining
 * @tail:    nonzero to append at end of list
 *
 * Returns the new entry, or NULL on ENOMEM.
 */
blocked_t *block_client(blocked_t **blocked, resmgr_context_t *ctp,
                        size_t offset, size_t size, size_t nbytes, int tail)
{
    blocked_t *b;

    if ((b = malloc(sizeof(blocked_t))) != NULL) {
        b->rcvid = ctp->rcvid;
        b->scoid = ctp->info.scoid;
        b->coid = ctp->info.coid;
        b->offset = offset;
        b->size = size;
        b->nbytes = nbytes;
        if (tail) {
            while (*blocked != NULL)
                blocked = &(*blocked)->link;
        }
        b->link = *blocked;
        *blocked = b;
    }
    return b;
}

/*
 * unblock_clients() - unblock clients from a pipe's waiting list
 *
 * @blocked: pointer to list head
 * @ctp:     resmgr context (NULL = unblock all)
 * @match:   if nonzero, match by rcvid; else match by scoid/coid
 * @error:   status to deliver (EOK, -EINTR, EPIPE, etc.)
 */
void unblock_clients(blocked_t **blocked, resmgr_context_t *ctp,
                     int match, int error)
{
    blocked_t *b;

    while ((b = *blocked) != NULL) {
        if ((ctp == NULL) ||
            (match && b->rcvid == ctp->rcvid) ||
            (!match && b->scoid == ctp->info.scoid &&
             b->coid == ctp->info.coid)) {
            if (error == EOK) {
                MsgReply(b->rcvid, 0, NULL, 0);
            } else if (error == -EINTR) {
                if (b->size != b->nbytes)
                    MsgReply(b->rcvid, (int)(b->size - b->nbytes), NULL, 0);
                else
                    MsgError(b->rcvid, EINTR);
            } else {
                if (error == EPIPE)
                    MsgDeliverEvent(b->rcvid, &Event);
                MsgError(b->rcvid, error);
            }
            *blocked = b->link;
            free(b);
        } else {
            blocked = &b->link;
        }
    }
}

/*
 * open_semantics() - handle pipe/fifo open blocking requirements
 *
 * @pipe:   the pipe being opened
 * @ctp:    resmgr context
 * @ioflag: open flags
 *
 * Returns EOK, _RESMGR_NOREPLY, or an errno.
 */
int open_semantics(pipe_t *pipe, resmgr_context_t *ctp, int ioflag)
{
    int error;

    if (!(ioflag & (_IO_FLAG_RD | _IO_FLAG_WR)))
        error = EOK;
    else if (pipe->attr.rcount != 0 && pipe->attr.wcount != 0)
        unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_OBAND],
                        NULL, -1, error = EOK);
    else if (ioflag & O_NONBLOCK)
        error = EOK;
    else if (block_client(&pipe->waiting[IOFUNC_NOTIFY_OBAND],
                          ctp, 0, 0, 0, 0) == NULL)
        error = ENOMEM;
    else
        error = _RESMGR_NOREPLY;
    return error;
}

/*
 * resmgr_pipe_open() - open handler for unnamed pipes and /dev/pipe
 *
 * @ctp:    resmgr context
 * @msg:    open message
 * @handle: pipe handle
 * @extra:  extra data (unused)
 */
int resmgr_pipe_open(resmgr_context_t *ctp, io_open_t *msg,
                     RESMGR_HANDLE_T *handle, void *extra)
{
    pipe_t *pipe;
    struct _client_info info;
    int error, ioflag;

    ioflag = (int)(msg->connect.ioflag & (_IO_FLAG_RD | _IO_FLAG_WR));
    if (msg->connect.file_type == _FTYPE_ANY) {
        error = (ioflag != 0) ? EACCES :
            iofunc_open_default(ctp, msg, &handle->attr, extra);
    } else if (msg->connect.file_type == _FTYPE_PIPE) {
        if (iofunc_client_info(ctp, (int)msg->connect.ioflag, &info) != EOK)
            error = ESRCH;
        else if (ioflag != _IO_FLAG_RD)
            error = EINVAL;
        else if ((pipe = create_pipe(&Pipes, NULL,
                                     Pipes.attr.mode, &info)) == NULL)
            error = ENOMEM;
        else if ((error = iofunc_open(ctp, msg, &pipe->attr,
                                      NULL, &info)) != EOK)
            release_pipe(pipe, error);
        else if ((error = iofunc_ocb_attach(ctp, msg, NULL,
                                            &pipe->attr, NULL)) != EOK)
            release_pipe(pipe, error);
        else
            iofunc_attr_unlock(&pipe->attr);
    } else {
        error = ENOSYS;
    }
    return error;
}

/*
 * resmgr_pipe_unlink() - unlink handler (pipes are unnamed, so reject)
 */
int resmgr_pipe_unlink(resmgr_context_t *ctp, io_unlink_t *msg,
                       RESMGR_HANDLE_T *handle, void *extra)
{
    return EACCES;
}

/*
 * resmgr_pipe_read() - read handler for pipes and FIFOs
 *
 * @ctp: resmgr context
 * @msg: read message
 * @ocb: open control block
 */
int resmgr_pipe_read(resmgr_context_t *ctp, io_read_t *msg,
                     RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    blocked_t *b;
    size_t nbytes, count;
    int error, nonblock;
    ssize_t chunk;

    pipe = OCB2PIPE(ocb);
    if ((error = iofunc_read_verify(ctp, msg, ocb, &nonblock)) != EOK)
        return error;
    if ((msg->i.xtype & _IO_XTYPE_MASK) == _IO_XTYPE_OFFSET)
        return ESPIPE;
    else if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;
    if (!(nbytes = msg->i.nbytes))
        return EOK;
    count = 0;
    chunk = 0;
    while (pipe->attr.nbytes != 0 && count < nbytes) {
        chunk = read_from_pipe(pipe, ctp->rcvid,
                               nbytes - count, count);
        if (chunk > 0)
            count += (size_t)chunk;
        else if (!count)
            return (int)-chunk;
        else
            break;
        check_writers(pipe);
    }
    if (!count) {
        _IO_SET_READ_NBYTES(ctp, 0);
        if (!pipe->attr.wcount)
            error = EOK;
        else if (nonblock)
            error = EAGAIN;
        else if ((b = block_client(
                      &pipe->waiting[IOFUNC_NOTIFY_INPUT],
                      ctp, 0, nbytes, nbytes, !0)) == NULL)
            error = ENOMEM;
        else
            error = _RESMGR_NOREPLY;
    } else if ((size_t)chunk == nbytes) {
        error = _RESMGR_NOREPLY;
    } else {
        _IO_SET_READ_NBYTES(ctp, count);
        error = EOK;
    }
    return error;
}

/*
 * resmgr_pipe_write() - write handler for pipes and FIFOs
 *
 * @ctp: resmgr context
 * @msg: write message
 * @ocb: open control block
 */
int resmgr_pipe_write(resmgr_context_t *ctp, io_write_t *msg,
                      RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    blocked_t *b;
    size_t nbytes, count, offset;
    int error, nonblock, trans;
    ssize_t chunk;

    pipe = OCB2PIPE(ocb);
    if ((error = iofunc_write_verify(ctp, msg, ocb, &nonblock)) != EOK)
        return error;
    if ((msg->i.xtype & _IO_XTYPE_MASK) == _IO_XTYPE_OFFSET)
        return ESPIPE;
    else if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return ENOSYS;
    if (!pipe->attr.rcount)
        return MsgDeliverEvent(ctp->rcvid, &Event), EPIPE;
    if (!(nbytes = (size_t)msg->i.nbytes))
        return EOK;
    count = 0;
    chunk = 0;
    offset = (size_t)ctp->offset + sizeof(io_write_t);
    trans = !pipe->attr.nbytes;
    if (nbytes > AtomicSize) {
        while (nbytes > count &&
               (size_t)pipe->attr.nbytes != BufferSize) {
            chunk = write_to_pipe(pipe, ctp->rcvid,
                                  nbytes - count, offset + count, ctp);
            if (chunk > 0)
                count += (size_t)chunk;
            else if (!count)
                return (int)-chunk;
            else
                break;
            check_readers(pipe, trans);
            trans = 0;
        }
    } else if (BufferSize - (size_t)pipe->attr.nbytes >= nbytes) {
        chunk = write_to_pipe(pipe, ctp->rcvid, nbytes,
                              offset, ctp);
        if (chunk > 0)
            count += (size_t)chunk;
        else
            return (int)-chunk;
        check_readers(pipe, trans);
    }
    if (!count && nonblock) {
        error = EAGAIN;
    } else if (count != nbytes && chunk >= 0 && !nonblock) {
        b = block_client(&pipe->waiting[IOFUNC_NOTIFY_OUTPUT],
                         ctp, offset + count, nbytes,
                         nbytes - count, !0);
        if (b == NULL)
            error = ENOMEM;
        else
            error = _RESMGR_NOREPLY;
    } else {
        _IO_SET_WRITE_NBYTES(ctp, count);
        error = EOK;
    }
    return error;
}

/*
 * resmgr_pipe_closeocb() - last-close handler for pipes and FIFOs
 *
 * @ctp:      resmgr context
 * @reserved: unused
 * @ocb:      open control block
 */
int resmgr_pipe_closeocb(resmgr_context_t *ctp, void *reserved,
                         RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    unsigned flags;

    pipe = OCB2PIPE(ocb);
    iofunc_attr_lock(&pipe->attr);
    flags = (unsigned)iofunc_ocb_detach(ctp, ocb);
    iofunc_ocb_free(ocb);
    if (S_ISFIFO(pipe->attr.mode) && flags != 0) {
        if (flags & IOFUNC_OCB_LAST_READER) {
            unblock_clients(
                &pipe->waiting[IOFUNC_NOTIFY_OUTPUT],
                NULL, -1, EPIPE);
            iofunc_notify_trigger(pipe->notify, INT_MAX,
                                  IOFUNC_NOTIFY_OUTPUT);
        }
        if (flags & IOFUNC_OCB_LAST_WRITER) {
            unblock_clients(
                &pipe->waiting[IOFUNC_NOTIFY_INPUT],
                NULL, -1, EOK);
            iofunc_notify_trigger(pipe->notify, INT_MAX,
                                  IOFUNC_NOTIFY_INPUT);
        }
        if (flags & IOFUNC_OCB_LAST_INUSE) {
            pipe->attr.nbytes = 0;
            pipe->rd = pipe->wr = 0;
        }
    }
    update_pipe(pipe, !0);
    release_pipe(pipe, EOK);
    return EOK;
}

/*
 * resmgr_pipe_stat() - fstat handler for pipes and FIFOs
 *
 * @ctp: resmgr context
 * @msg: stat message
 * @ocb: open control block
 */
int resmgr_pipe_stat(resmgr_context_t *ctp, io_stat_t *msg,
                     RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    int error;

    pipe = OCB2PIPE(ocb);
    update_pipe(pipe, !0);
    if ((error = iofunc_stat(ctp, &pipe->attr, &msg->o)) == EOK) {
        if (S_ISFIFO(pipe->attr.mode)) {
            msg->o.st_dev = (msg->o.st_dev & (dev_t)~ND_NODE_MASK) |
                            (pipe->devno & ND_NODE_MASK);
            msg->o.st_blksize = (blksize_t)AtomicSize;
            msg->o.st_nblocks =
                (_Int32t)((BufferSize - 1) / AtomicSize + 1);
        }
        error = _RESMGR_PTR(ctp, &msg->o, sizeof(msg->o));
    }
    return error;
}

/*
 * resmgr_pipe_notify() - select/poll handler for pipes and FIFOs
 *
 * @ctp: resmgr context
 * @msg: notify message
 * @ocb: open control block
 */
int resmgr_pipe_notify(resmgr_context_t *ctp, io_notify_t *msg,
                       RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    int error, trigger;

    pipe = OCB2PIPE(ocb);
    if (!S_ISFIFO(pipe->attr.mode)) {
        error = EBADF;
    } else {
        trigger = 0;
        if ((int)pipe->attr.nbytes >=
                NotifyCounts[IOFUNC_NOTIFY_INPUT] ||
            !pipe->attr.wcount)
            trigger |= _NOTIFY_COND_INPUT;
        if ((int)(BufferSize - (size_t)pipe->attr.nbytes) >=
                NotifyCounts[IOFUNC_NOTIFY_OUTPUT] ||
            !pipe->attr.rcount)
            trigger |= _NOTIFY_COND_OUTPUT;
        error = iofunc_notify(ctp, msg, pipe->notify,
                              trigger, NotifyCounts, NULL);
    }
    return error;
}

/*
 * resmgr_pipe_devctl() - devctl handler (FIONREAD only)
 *
 * @ctp: resmgr context
 * @msg: devctl message
 * @ocb: open control block
 */
int resmgr_pipe_devctl(resmgr_context_t *ctp, io_devctl_t *msg,
                       RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    uint32_t *fionread;
    int error;

    pipe = OCB2PIPE(ocb);
    if (S_ISFIFO(pipe->attr.mode) &&
        msg->i.dcmd == DCMD_CHR_ISCHARS) {
        fionread = (uint32_t *)_DEVCTL_DATA(msg->o);
        msg->o.ret_val = EOK;
        *fionread = !(ocb->ioflag & _IO_FLAG_RD) ? 0 :
            (ctp->info.flags & QRV_MI_ENDIAN_DIFF) ?
            ENDIAN_RET32((uint32_t)pipe->attr.nbytes) :
            (uint32_t)pipe->attr.nbytes;
        error = _RESMGR_PTR(ctp, &msg->o,
                            sizeof(msg->o) + sizeof(*fionread));
    } else {
        error = iofunc_devctl(ctp, msg, ocb, &pipe->attr);
    }
    return error;
}

/*
 * resmgr_pipe_unblock() - unblock handler (by rcvid)
 *
 * @ctp: resmgr context
 * @msg: pulse message
 * @ocb: open control block
 */
int resmgr_pipe_unblock(resmgr_context_t *ctp, io_pulse_t *msg,
                        RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    struct _msg_info info;

    pipe = OCB2PIPE(ocb);
    if (MsgInfo(ctp->rcvid, &info) != -1 &&
        (info.flags & QRV_MI_UNBLOCK_REQ)) {
        iofunc_attr_lock(&pipe->attr);
        unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_INPUT],
                        ctp, !0, EINTR);
        unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_OUTPUT],
                        ctp, !0, -EINTR);
        unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_OBAND],
                        ctp, !0, EINTR);
        iofunc_attr_unlock(&pipe->attr);
    }
    return _RESMGR_NOREPLY;
}

/*
 * resmgr_pipe_pathconf() - pathconf handler (PC_PIPE_BUF)
 *
 * @ctp: resmgr context
 * @msg: pathconf message
 * @ocb: open control block
 */
int resmgr_pipe_pathconf(resmgr_context_t *ctp, io_pathconf_t *msg,
                         RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    int error;

    pipe = OCB2PIPE(ocb);
    if (S_ISFIFO(pipe->attr.mode) && msg->i.name == _PC_PIPE_BUF) {
        _IO_SET_PATHCONF_VALUE(ctp, AtomicSize);
        error = EOK;
    } else {
        error = iofunc_pathconf(ctp, msg, ocb, &pipe->attr);
    }
    return error;
}

/*
 * resmgr_pipe_lseek() - lseek handler (seeking on pipes is illegal)
 */
int resmgr_pipe_lseek(resmgr_context_t *ctp, io_lseek_t *msg,
                      RESMGR_OCB_T *ocb)
{
    return ESPIPE;
}

/*
 * xtrapermsopenfd() - helper for openfd with extra permissions
 */
static int xtrapermsopenfd(resmgr_context_t *ctp, io_openfd_t *msg,
                           RESMGR_OCB_T *ocb, int perms)
{
    int save, error;

    save = ocb->ioflag;
    ocb->ioflag |= perms;
    error = iofunc_openfd(ctp, msg, ocb, ocb->attr);
    ocb->ioflag = save;
    return error;
}

/*
 * fakeopen() - construct a fake open message for internal pipe creation
 */
static io_open_t *fakeopen(io_open_t *msg)
{
    memset(msg, 0, sizeof(io_open_t));
    msg->connect.type = _IO_CONNECT;
    msg->connect.subtype = _IO_CONNECT_OPEN;
    msg->connect.file_type = _FTYPE_PIPE;
    msg->connect.ioflag = _IO_FLAG_RD;
    msg->connect.access = _IO_FLAG_RD | _IO_FLAG_WR;
    msg->connect.sflag = SH_DENYNO;
    msg->connect.path_len = 1;
    return msg;
}

/*
 * resmgr_pipe_openfd() - openfd handler (coordination with libc pipe())
 *
 * @ctp: resmgr context
 * @msg: openfd message
 * @ocb: open control block
 */
int resmgr_pipe_openfd(resmgr_context_t *ctp, io_openfd_t *msg,
                       RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    io_open_t omsg;
    int error, ioflag;

    pipe = OCB2PIPE(ocb);
    ioflag = msg->i.ioflag & (_IO_FLAG_RD | _IO_FLAG_WR);
    if (msg->i.xtype == _IO_OPENFD_NONE) {
        if (S_ISDIR(pipe->attr.mode) || pipe->name != NULL)
            error = ENOSYS;
        else if (ioflag != _IO_FLAG_RD)
            error = EOPNOTSUPP;
        else
            error = resmgr_pipe_open(ctp, fakeopen(&omsg),
                                     &Pipes, NULL);
    } else if (msg->i.xtype == _IO_OPENFD_PIPE) {
        if (pipe->attr.wcount != 0)
            error = EBUSY;
        else if (ioflag != _IO_FLAG_WR)
            error = EOPNOTSUPP;
        else
            error = xtrapermsopenfd(ctp, msg, ocb, ioflag);
    } else {
        error = ENOSYS;
    }
    return error;
}

/*
 * resmgr_pipe_fdinfo() - fdinfo handler (provide name for the pipe)
 *
 * @ctp: resmgr context
 * @msg: fdinfo message
 * @ocb: open control block
 */
int resmgr_pipe_fdinfo(resmgr_context_t *ctp, io_fdinfo_t *msg,
                       RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;
    char *name;
    int error;
    size_t ulen, xlen, len;

    pipe = OCB2PIPE(ocb);
    ulen = (size_t)msg->i.path_len;
    xlen = (size_t)ctp->msg_max_size - (size_t)ctp->offset -
           sizeof(msg->o);
    name = (char *)(&msg->o + 1);
    if ((error = iofunc_fdinfo(ctp, ocb, &pipe->attr,
                               &msg->o.info)) == EOK) {
        if (S_ISNAM(pipe->attr.mode))
            len = (size_t)sprintf(name, "%.*s", (int)xlen,
                                  Pipes.name) + 1;
        else if (pipe->name == NULL)
            len = (size_t)sprintf(name, "(pipe)") + 1;
        else
            len = (size_t)sprintf(name, "/%.*s", (int)(xlen - 1),
                                  pipe->name) + 1;
        _IO_SET_FDINFO_LEN(ctp, len);
        error = _RESMGR_PTR(ctp, &msg->o,
                            sizeof(msg->o) + min(ulen, len));
    }
    return error;
}

/*
 * resmgr_pipe_closedup() - close-dup handler (unblock by scoid/coid)
 *
 * @ctp: resmgr context
 * @msg: close message
 * @ocb: open control block
 */
int resmgr_pipe_closedup(resmgr_context_t *ctp, io_close_t *msg,
                         RESMGR_OCB_T *ocb)
{
    pipe_t *pipe;

    pipe = OCB2PIPE(ocb);
    iofunc_attr_lock(&pipe->attr);
    unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_INPUT],
                    ctp, 0, EBADF);
    unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_OUTPUT],
                    ctp, 0, EBADF);
    unblock_clients(&pipe->waiting[IOFUNC_NOTIFY_OBAND],
                    ctp, 0, EBADF);
    iofunc_notify_remove(ctp, pipe->notify);
    iofunc_attr_unlock(&pipe->attr);
    return iofunc_close_dup_default(ctp, msg, ocb);
}

/*
 * resmgr_pipe_lockocb() - OCB lock handler
 */
int resmgr_pipe_lockocb(resmgr_context_t *ctp, void *reserved,
                        RESMGR_OCB_T *ocb)
{
    return iofunc_attr_lock(ocb->attr);
}

/*
 * resmgr_pipe_unlockocb() - OCB unlock handler
 */
int resmgr_pipe_unlockocb(resmgr_context_t *ctp, void *reserved,
                          RESMGR_OCB_T *ocb)
{
    update_pipe(OCB2PIPE(ocb), 0);
    return iofunc_attr_unlock(ocb->attr);
}

/*
 * resmgr_fifo_open() - open handler for named FIFOs
 *
 * @ctp:    resmgr context
 * @msg:    open message
 * @handle: fifo handle
 * @extra:  extra data (unused)
 */
int resmgr_fifo_open(resmgr_context_t *ctp, io_open_t *msg,
                     RESMGR_HANDLE_T *handle, void *extra)
{
    pipe_t *pipe;
    int error;

    if (msg->connect.file_type != _FTYPE_PIPE) {
        error = ENOSYS;
    } else if ((error = acquire_pipe(&Fifos, msg->connect.path,
                                     &pipe)) == EOK) {
        if ((error = iofunc_open(ctp, msg, &pipe->attr,
                                 NULL, NULL)) != EOK)
            release_pipe(pipe, error);
        else if ((int)(msg->connect.ioflag &
                  (_IO_FLAG_RD | _IO_FLAG_WR)) == _IO_FLAG_WR &&
                 !pipe->attr.rcount &&
                 ((int)msg->connect.ioflag & O_NONBLOCK))
            release_pipe(pipe, error = ENXIO);
        else if ((error = iofunc_ocb_attach(ctp, msg, NULL,
                                            &pipe->attr,
                                            NULL)) != EOK)
            release_pipe(pipe,
                (iofunc_ocb_detach(ctp,
                    _resmgr_ocb(ctp, &ctp->info)), error));
        else if ((error = open_semantics(pipe, ctp,
                     (int)msg->connect.ioflag)) != EOK &&
                 error != _RESMGR_NOREPLY)
            release_pipe(pipe,
                (iofunc_ocb_detach(ctp,
                    _resmgr_ocb(ctp, &ctp->info)), error));
        else
            iofunc_attr_unlock(&pipe->attr);
    }
    return error;
}

/*
 * cleanup() - unblock all clients on shutdown
 *
 * @head: list head (Pipes or Fifos)
 */
void cleanup(pipe_t *head)
{
    while ((head = head->link) != NULL) {
        unblock_clients(&head->waiting[IOFUNC_NOTIFY_INPUT],
                        NULL, -1, EBADF);
        unblock_clients(&head->waiting[IOFUNC_NOTIFY_OUTPUT],
                        NULL, -1, EBADF);
        unblock_clients(&head->waiting[IOFUNC_NOTIFY_OBAND],
                        NULL, -1, EBADF);
        iofunc_notify_trigger(head->notify, INT_MAX,
                              IOFUNC_NOTIFY_INPUT);
        iofunc_notify_trigger(head->notify, INT_MAX,
                              IOFUNC_NOTIFY_OUTPUT);
        iofunc_notify_trigger(head->notify, INT_MAX,
                              IOFUNC_NOTIFY_OBAND);
    }
}

/*
 * parsesize() - parse a size string with optional K/M suffix
 *
 * @str: input string (e.g. "8K", "1M", "4096")
 *
 * Returns the parsed size, or 0 on error.
 */
size_t parsesize(const char *str)
{
    char *cp;
    long number;
    char suffix;

    number = strtol(str, &cp, 0);
    if (number <= 0)
        return 0;
    suffix = (char)toupper((unsigned char)*cp);
    if (suffix == 'B')
        number *= 1, ++cp;
    else if (suffix == 'K')
        number <<= 10, ++cp;
    else if (suffix == 'M')
        number <<= 20, ++cp;
    return (*cp == '\0') ? (size_t)number : 0;
}

/*
 * fatal() - print an error message and exit
 *
 * @errmsg: printf-style format string
 */
void fatal(const char *errmsg, ...)
{
    extern char *__progname;
    va_list args;

    fprintf(stderr, "%s: ", __progname);
    va_start(args, errmsg);
    vfprintf(stderr, errmsg, args);
    va_end(args);
    fprintf(stderr, "\n");
    exit(EXIT_FAILURE);
}

int main(int argc, char *argv[])
{
    int opt;
    int daemonize = 1;

    BufferSize = PIPE_SIZE;
    AtomicSize = PIPE_ATOMIC;
    SelWrite1 = !0;
    while ((opt = getopt(argc, argv, ":1a:s:d")) != -1 ||
           optind < argc) {
        switch (opt) {
        case '1':
            SelWrite1 = 0;
            break;
        case 'a':
            if (!(AtomicSize = parsesize(optarg)))
                fatal("invalid atomic write size");
            break;
        case 's':
            if (!(BufferSize = parsesize(optarg)))
                fatal("invalid pipe buffer size");
            break;
        case ':':
            fatal("missing argument for '-%c'", optopt);
            break;
        case 'd':
            daemonize = 0;
            break;
        case '?':
            fatal("unknown option '-%c'", optopt);
            break;
        case -1:
            fatal("unknown operand '%s'", argv[optind]);
            break;
        }
    }
    BufferSize = max(BufferSize, AtomicSize);

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &PipeConnectFuncs,
                     _RESMGR_IO_NFUNCS, &PipeIoFuncs);
    PipeConnectFuncs.open = resmgr_pipe_open;
    PipeConnectFuncs.unlink = resmgr_pipe_unlink;
    PipeIoFuncs.read = resmgr_pipe_read;
    PipeIoFuncs.write = resmgr_pipe_write;
    PipeIoFuncs.close_ocb = resmgr_pipe_closeocb;
    PipeIoFuncs.stat = resmgr_pipe_stat;
    PipeIoFuncs.notify = resmgr_pipe_notify;
    PipeIoFuncs.devctl = resmgr_pipe_devctl;
    PipeIoFuncs.unblock = resmgr_pipe_unblock;
    PipeIoFuncs.pathconf = resmgr_pipe_pathconf;
    PipeIoFuncs.lseek = resmgr_pipe_lseek;
    PipeIoFuncs.openfd = resmgr_pipe_openfd;
    PipeIoFuncs.fdinfo = resmgr_pipe_fdinfo;
    PipeIoFuncs.close_dup = resmgr_pipe_closedup;
    PipeIoFuncs.lock_ocb = resmgr_pipe_lockocb;
    PipeIoFuncs.unlock_ocb = resmgr_pipe_unlockocb;

    iofunc_func_init(_RESMGR_CONNECT_NFUNCS, &FifoConnectFuncs,
                     0, NULL);
    FifoConnectFuncs.open = resmgr_fifo_open;

    if ((Dispatch = dispatch_create()) == NULL)
        fatal("unable to allocate resmgr context - %s",
              strerror(errno));
    memset(&ResmgrAttr, 0, sizeof(ResmgrAttr));
    ResmgrAttr.flags = RESMGR_FLAG_CROSS_ENDIAN;
    ResmgrAttr.nparts_max = 1;
    ResmgrAttr.msg_max_size =
        sizeof(struct _io_connect) + _POSIX_PATH_MAX;
    SIGEV_SIGNAL_THREAD_INIT(&Event, SIGPIPE, 0, SI_USER);
    NotifyCounts[IOFUNC_NOTIFY_INPUT] = 1;
    NotifyCounts[IOFUNC_NOTIFY_OBAND] = 1;
    NotifyCounts[IOFUNC_NOTIFY_OUTPUT] =
        SelWrite1 ? 1 : (int)AtomicSize;

    memset(&Mount, 0, sizeof(Mount));
    Mount.conf = IOFUNC_PC_CHOWN_RESTRICTED |
                 IOFUNC_PC_NO_TRUNC | IOFUNC_PC_SYNC_IO;
    Mount.blocksize = (int32_t)AtomicSize;
    memset(&Pipes, 0, sizeof(Pipes));
    iofunc_attr_init(&Pipes.attr,
                     S_IFNAM | S_IRUSR | S_IWUSR | S_IRGRP |
                     S_IWGRP | S_IROTH | S_IWOTH,
                     NULL, NULL);
    Pipes.attr.mount = &Mount;
    Pipes.attr.flags |= IOFUNC_ATTR_SYNTHETIC;
    Pipes.name = PIPE_NAME;
    {
        int rid = resmgr_attach(Dispatch, &ResmgrAttr, Pipes.name,
                                _FTYPE_PIPE, 0, &PipeConnectFuncs,
                                &PipeIoFuncs, &Pipes);
        if (rid == -1)
            fatal("unable to register as pipe handler - %s",
                  strerror(errno));
        Pipes.attr.rdev = (dev_t)rid;
    }
    resmgr_devino((int)Pipes.attr.rdev, &Mount.dev, &Pipes.attr.inode);
    memset(&Fifos, 0, sizeof(Fifos));
    iofunc_attr_init(&Fifos.attr, S_IFDIR | S_IPERMS, NULL, NULL);
    Fifos.attr.mount = &Mount;
    Fifos.name = NULL;
    {
        int rid = resmgr_attach(Dispatch, &ResmgrAttr, Fifos.name,
                                _FTYPE_PIPE,
                                _RESMGR_FLAG_DIR | _RESMGR_FLAG_AFTER |
                                _RESMGR_FLAG_FTYPEONLY,
                                &FifoConnectFuncs, &PipeIoFuncs,
                                &Fifos);
        if (rid == -1)
            fatal("unable to register as fifo handler - %s",
                  strerror(errno));
        Fifos.attr.rdev = (dev_t)rid;
    }

    memset(&PoolAttr, 0, sizeof(PoolAttr));
    pthread_attr_init(PoolAttr.attr = &ThreadAttr);
    pthread_attr_setdetachstate(&ThreadAttr,
                                PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&ThreadAttr, PIPE_STACKSIZE);
    PoolAttr.lo_water = 2;
    PoolAttr.hi_water = 4;
    PoolAttr.maximum = 12;
    PoolAttr.increment = 1;
    PoolAttr.context_alloc = resmgr_context_alloc;
    PoolAttr.context_free = resmgr_context_free;
    PoolAttr.block_func = resmgr_block;
    PoolAttr.unblock_func = resmgr_unblock;
    PoolAttr.handler_func = resmgr_handler;
    PoolAttr.handle = Dispatch;
    if ((Pool = thread_pool_create(&PoolAttr,
                                    POOL_FLAG_EXIT_SELF)) == NULL)
        fatal("unable to allocate thread pool - %s",
              strerror(errno));

    if (daemonize)
        procmgr_detach(EXIT_SUCCESS);

    /* POOL_FLAG_EXIT_SELF: main thread exits, pool threads take over. */
    thread_pool_start(Pool);

    /* NOTREACHED */
    return EXIT_SUCCESS;
}
