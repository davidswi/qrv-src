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
#include <fcntl.h>
#include <termios.h>
#include <devctl/dcmd_all.h>
#include <devctl/dcmd_chr.h>
#include "pinode.h"

static kmutex_t text_mutex = KMUTEX_INITIALIZER;
static dev_t text_devno;

/* Terminal state for /dev/console (minimal termios support for esh) */
static struct termios text_termios;
static pid_t text_pgrp;


static int text_read(resmgr_context_t * ctp, io_read_t * msg, void *ocb)
{
    unsigned ioflag = (unsigned)(uintptr_t) ocb;
    int c;

    if (!(ioflag & _IO_FLAG_RD)) {
        return EBADF;
    }

    if (ioflag & O_NONBLOCK) {
        if (msg->i.xtype & _IO_XFLAG_BLOCK) {
            ioflag &= ~(unsigned)O_NONBLOCK;
        }
    } else {
        if (msg->i.xtype & _IO_XFLAG_NONBLOCK) {
            ioflag |= O_NONBLOCK;
        }
    }

    switch (msg->i.xtype & _IO_XTYPE_MASK) {
    case _IO_XTYPE_NONE:
        break;
    default:
        // We don't handle this xtype, return error
        return ENOSYS;
    }

    if (!msg->i.nbytes) {
        // Nothing requested so return EOF
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    for (;;) {
        struct _msg_info info;
        uint64_t to;

        mutex_lock(&text_mutex);
        c = scrn_poll_key();
        mutex_unlock(&text_mutex);
        if (c >= 0) {
            break;
        }
        if (ioflag & O_NONBLOCK) {
            return EAGAIN;
        }
        to = 100 * 1000000ULL;
        (void) TimerTimeout_r(CLOCK_REALTIME, QRV_TIMEOUT_NANOSLEEP, 0, &to, NULL);
        if (MsgInfo(ctp->rcvid, &info) != -1 && (info.flags & QRV_MI_UNBLOCK_REQ)) {
            return EINTR;
        }
    }
    if (c > 0xff) {
        // Non-ascii so return EOF
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    /* ICRNL: convert CR to NL (standard termios input processing) */
    if ((text_termios.c_iflag & ICRNL) && c == '\r')
        c = '\n';

    /* ECHO: terminal driver responsibility per POSIX */
    if (text_termios.c_lflag & ECHO) {
        char ch = (char)c;
        mutex_lock(&text_mutex);
        if (ch == '\r' || ch == '\n')
            scrn_display("\r\n", 2);
        else if (ch >= ' ')
            scrn_display(&ch, 1);
        mutex_unlock(&text_mutex);
    }

    *(char *) msg = (char)c;
    _IO_SET_READ_NBYTES(ctp, 1);
    return _RESMGR_PTR(ctp, msg, 1);
}

static int text_write(resmgr_context_t * ctp, io_write_t * msg, void *ocb)
{
    unsigned ioflag = (unsigned)(uintptr_t) ocb;

    if (!(ioflag & _IO_FLAG_WR)) {
        return EBADF;
    }

    switch (msg->i.xtype & _IO_XTYPE_MASK) {
    case _IO_XTYPE_NONE:
        break;
    default:
        // We don't handle this xtype, return error
        return ENOSYS;
    }
    if (msg->i.nbytes > (_Int32t)(ctp->msg_max_size - sizeof msg->i)) {
        msg->i.nbytes = (_Int32t)(ctp->msg_max_size - sizeof msg->i);
    }
    mutex_lock(&text_mutex);
    scrn_display((char *)(&msg->i) + sizeof msg->i, (size_t)msg->i.nbytes);
    mutex_unlock(&text_mutex);
    _IO_SET_WRITE_NBYTES(ctp, msg->i.nbytes);
    return EOK;
}

static int text_stat(resmgr_context_t * ctp, io_stat_t * msg, void *ocb)
{
    memset(&msg->o, 0x00, sizeof msg->o);
    msg->o.st_ino = PINO_TEXT;
    msg->o.st_size = 1;
    msg->o.st_ctime = msg->o.st_mtime = msg->o.st_atime = time(0);
    msg->o.st_mode = 0666 | S_IFCHR;
    msg->o.st_nlink = 1;
    msg->o.st_dev = (ctp->info.srcnd << ND_NODE_BITS) | path_devno;
    msg->o.st_rdev = (ctp->info.srcnd << ND_NODE_BITS) | text_devno;
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
}

static int text_devctl(resmgr_context_t * ctp, io_devctl_t * msg, void *ocb)
{
    union {
        int oflag;
        int mountflag;
        struct termios tios;
        pid_t pgrp;
    } *data = (void *) (msg + 1);
    unsigned ioflag = (unsigned)(uintptr_t) ocb;
    size_t nbytes = 0;

    switch ((unsigned) msg->i.dcmd) {
    case DCMD_ALL_GETFLAGS:
        data->oflag = (int)(ioflag & ~(unsigned)O_ACCMODE) | (int)((ioflag - 1) & (unsigned)O_ACCMODE);
        nbytes = sizeof data->oflag;
        break;

    case DCMD_ALL_SETFLAGS:
        break;

    case DCMD_CHR_ISATTY:
        break;

    case DCMD_CHR_TCGETATTR:
        memcpy(data, &text_termios, sizeof(struct termios));
        nbytes = sizeof(struct termios);
        break;

    case DCMD_CHR_TCSETATTR:
    case DCMD_CHR_TCSETATTRD:
    case DCMD_CHR_TCSETATTRF:
        memcpy(&text_termios, data, sizeof(struct termios));
        break;

    case DCMD_CHR_TCGETPGRP:
        *(pid_t *)data = text_pgrp;
        nbytes = sizeof(pid_t);
        break;

    case DCMD_CHR_TCSETPGRP:
        text_pgrp = *(pid_t *)data;
        break;

    case DCMD_CHR_TCGETSID:
        *(pid_t *)data = text_pgrp;
        nbytes = sizeof(pid_t);
        break;

    case DCMD_CHR_TCFLUSH:
    case DCMD_CHR_TCDRAIN:
    case DCMD_CHR_TCFLOW:
        break;

    default:
        return ENOSYS;
    }

    if (nbytes) {
        msg->o.ret_val = 0;
        return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o + nbytes);
    }
    return EOK;
}

static const resmgr_io_funcs_t text_io_funcs = {
    _RESMGR_IO_NFUNCS,
    text_read,
    text_write,
    0,
    text_stat,
    0,
    text_devctl
};

static int text_open(resmgr_context_t * ctp, io_open_t * msg, void *handle, void *extra)
{
    DBGOUT("text_open: rcvid=0x%x ioflag=0x%x\n", ctp->rcvid, msg->connect.ioflag);
    if (resmgr_open_bind(ctp, (void *)(uintptr_t) msg->connect.ioflag, 0) == -1) {
        kprintf("text_open: resmgr_open_bind FAILED errno=%d\n", errno);
        return errno;
    }
    return EOK;
}

static const resmgr_connect_funcs_t text_connect_funcs = {
    _RESMGR_CONNECT_NFUNCS,
    text_open
};

void devtext_init(void)
{
    /* Sensible terminal defaults so the shell gets ECHO | ICANON */
    text_termios.c_iflag = ICRNL | BRKINT;
    text_termios.c_oflag = OPOST | ONLCR;
    text_termios.c_cflag = CS8 | CREAD | HUPCL;
    text_termios.c_lflag = ECHO | ECHOE | ECHOK | ICANON | ISIG;
    text_termios.c_cc[VEOF]   = 0x04;  /* ^D */
    text_termios.c_cc[VEOL]   = 0;
    text_termios.c_cc[VERASE] = 0x08;  /* ^H */
    text_termios.c_cc[VINTR]  = 0x03;  /* ^C */
    text_termios.c_cc[VKILL]  = 0x15;  /* ^U */
    text_termios.c_cc[VMIN]   = 1;
    text_termios.c_cc[VQUIT]  = 0x1c;  /* ^\ */
    text_termios.c_cc[VSUSP]  = 0x1a;  /* ^Z */
    text_termios.c_cc[VTIME]  = 0;

    resmgr_attach(dpp, NULL, "/dev/text", 0, 0, &text_connect_funcs, &text_io_funcs, 0);
    rsrcdbmgr_proc_devno("dev", &text_devno, -1, 0);
}
