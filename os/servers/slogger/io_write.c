/*
 * QRV Operating System — System Logger (slogger)
 *
 * io_write / io_console_write handlers — insert events into circular buffer.
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Original copyright:      (c) 2007 QNX Software Systems.
 * Modifications copyright: (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include "externs.h"

#define _SLOG_MINSIZE (3 * sizeof(int))

static int
_io_write_log(resmgr_context_t *ctp, io_write_t *msg, iofunc_ocb_t *ocb,
              unsigned cnt, int txt)
{
    unsigned n;
    int *ptr;
    int *ptr2;
    struct slogdev *trp;
    struct waiting *wap;
    struct timeval tval;
    int txt_hdr[_SLOG_HDRINTS] = { _SLOG_TEXTBIT, 0, 0 };

    /*
     * The /dev/console entrypoint doesn't add the HDRINTS, so if this
     * is a /dev/console entry, we'll have to add the space for the headers
     * here.
     */
    if (txt)
        cnt += _SLOG_HDRINTS;

    /* If no room, remove events to make room.  This is the normal case
     * after we have been running for a while. */
    trp = (struct slogdev *)ocb->attr;
    while (((unsigned)NumInts - trp->cnt) < cnt) {
        n = (unsigned)_SLOG_GETCOUNT(*trp->get) + _SLOG_HDRINTS;
        check_overrun(trp, trp->get, (int)n);
        trp->cnt -= n;
        trp->get += n;
        if (trp->get >= trp->end)
            trp->get = trp->beg + (trp->get - trp->end);
    }

    /* Patch in the size of the event and the time. */
    if (txt) {
        ptr = txt_hdr;
        ptr2 = (int *)(sizeof(msg->i) + (char *)&msg->i);
    } else {
        ptr = (int *)(sizeof(msg->i) + (char *)&msg->i);
        ptr2 = ptr + _SLOG_HDRINTS;
    }
    gettimeofday(&tval, NULL);
    {
        unsigned msecs = (unsigned)(tval.tv_usec / 1000);
        ptr[0] = (int)((((unsigned)*ptr & ~0x00fffff0u) | (msecs << 4)) |
                        ((cnt - _SLOG_HDRINTS) << 16));
        ptr[2] = (int)tval.tv_sec;
    }

    /* Echo text events to stdout if -t flag is set */
    if (TeeStdout && (ptr[0] & _SLOG_TEXTBIT)) {
        int major = _SLOG_GETMAJOR(ptr[1]);
        int sev = _SLOG_GETSEVERITY(ptr[0]);
        const char *text = (const char *)ptr2;
        printf("[%d.%d] %s", major, sev, text);
        if (text[0] && text[strlen(text) - 1] != '\n')
            putchar('\n');
        fflush(stdout);
    }

    if (Verbose >= 3)
        printf("Add %5ld %5u Put: %p, beg: %p end: %p\n",
               trp->put - trp->beg, cnt, (void *)trp->put,
               (void *)trp->beg, (void *)trp->end);

    /* Insert first the hdrints, and then the buffer.
     * Check for wrap in the circular buffer. */
    if (trp->put + _SLOG_HDRINTS >= trp->end) {
        n = (unsigned)(trp->end - trp->put);
        memcpy(trp->put, ptr, n * sizeof(int));
        memcpy(trp->beg, ptr + n, (_SLOG_HDRINTS - n) * sizeof(int));
        trp->put = trp->beg + _SLOG_HDRINTS - n;
    } else {
        memcpy(trp->put, ptr, _SLOG_HDRINTS * sizeof(int));
        trp->put += _SLOG_HDRINTS;
    }
    cnt -= _SLOG_HDRINTS;
    trp->cnt += _SLOG_HDRINTS;

    /* Second part: the payload data */
    if (trp->put + cnt >= trp->end) {
        n = (unsigned)(trp->end - trp->put);
        memcpy(trp->put, ptr2, n * sizeof(int));
        memcpy(trp->beg, ptr2 + n, (cnt - n) * sizeof(int));
        trp->put = trp->beg + cnt - n;
    } else {
        memcpy(trp->put, ptr2, cnt * sizeof(int));
        trp->put += cnt;
    }
    trp->cnt += cnt;

    /*
     * PR 8029: ensure put != get (except at start), since read side
     * uses that condition for "empty buffer".
     */
    if (trp->put == trp->get) {
        n = (unsigned)_SLOG_GETCOUNT(*trp->get) + _SLOG_HDRINTS;
        check_overrun(trp, trp->get, (int)n);
        trp->cnt -= n;
        trp->get += n;
        if (trp->get >= trp->end)
            trp->get = trp->beg + (trp->get - trp->end);
    }

    /* PR 26878: wake up readers in priority order. */
    while ((wap = trp->waiting)) {
        trp->waiting = wap->next;
        ctp->rcvid = wap->rcvid;
        free(wap);
        if (resmgr_msg_again(ctp, ctp->rcvid) == -1) {
            if (Verbose >= 3)
                printf("resmgr_msg_again failed\n");
        }
    }

    return EOK;
}


int io_write(resmgr_context_t *ctp, io_write_t *msg, iofunc_ocb_t *ocb)
{
    int status;
    int nonblock;
    unsigned cnt;
    size_t nbytes;

    if ((status = iofunc_write_verify(ctp, msg, ocb, &nonblock)) != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return EINVAL;

    /* Round up to int boundary */
    nbytes = ((size_t)msg->i.nbytes + (sizeof(int) - 1)) & ~(sizeof(int) - 1);
    if (nbytes < _SLOG_MINSIZE || nbytes > _SLOG_MAXSIZE)
        return EINVAL;

    cnt = (unsigned)(nbytes / sizeof(int));

    /* PR 26878: reply immediately to avoid priority inversion. */
    MsgReply(ctp->rcvid, (int)nbytes, NULL, 0);

    _io_write_log(ctp, msg, ocb, cnt, 0);

    return _RESMGR_NOREPLY;
}


void check_overrun(struct slogdev *trp, int *ptr, int cnt)
{
    struct ocbs *list;
    IOFUNC_OCB_T *ocb;
    int *get;

    if (cnt == 0)
        return;

    for (list = trp->ocbs; list; list = list->next) {
        if ((ocb = list->ocb) && (get = OCBGET(ocb))) {
            if (ptr == NULL && cnt == -1) {
                if (Verbose >= 2)
                    printf("Reset blocked reader\n");
                OCBGET(ocb) = NULL;
            } else if (get == ptr && ptr != trp->put) {
                if (Verbose >= 1)
                    printf("Overrun %ld %d\n", get - trp->beg, cnt);
                get += cnt;
                if (get >= trp->end)
                    get = trp->beg + (get - trp->end);
                OCBGET(ocb) = get;
            }
        }
    }
}


/*
 * io_console_write handles IO_WRITE messages to /dev/console.
 * These get put into the slog buffer without caller-provided headers.
 */
int io_console_write(resmgr_context_t *ctp, io_write_t *msg, iofunc_ocb_t *ocb)
{
    int status, nonblock, ret;
    size_t off, len, n;
    unsigned cnt;
    char *cptr;

    ret = EOK;
    cptr = (char *)(sizeof(msg->i) + (char *)&msg->i);
    off = 0;
    len = (size_t)msg->i.nbytes;

    if ((status = iofunc_write_verify(ctp, msg, ocb, &nonblock)) != EOK)
        return status;

    if ((msg->i.xtype & _IO_XTYPE_MASK) != _IO_XTYPE_NONE)
        return EINVAL;

    while (off < len) {
        /* Limit write to max payload, NULL terminate the string,
         * and figure out how many ints we're writing. */
        n = len - off;
        if (n > _SLOG_MAXSIZE - _SLOG_HDRINTS * sizeof(int) - 1)
            n = _SLOG_MAXSIZE - _SLOG_HDRINTS * sizeof(int) - 1;
        cptr[n] = '\0';
        cnt = (unsigned)(n / sizeof(int)) + 1;

        ret = _io_write_log(ctp, msg, ocb, cnt, 1);
        if (ret != EOK)
            break;

        off += n;

        if (off == len)
            break;

        ret = MsgRead(ctp->rcvid, cptr, (int)n, (int)(off + sizeof(msg->i)));
        if (ret <= 0)
            break;
    }

    _IO_SET_WRITE_NBYTES(ctp, (int)off);
    return ret;
}
