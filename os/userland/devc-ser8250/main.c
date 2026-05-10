/*
 * devc-ser8250 — 16550a UART serial driver for QRV-OS
 *
 * User-space resource manager that registers /dev/ser1.
 * Uses InterruptAttachThread + InterruptWait for RX interrupts.
 * Accesses UART registers via MMIO (mmap MAP_PHYS).
 *
 * Usage: devc-ser8250 [-b baud] [-p phys_addr] [-i irq]
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <termios.h>
#include <sys/mman.h>
#include <sys/qrv_core.h>
#include <sys/iomsg.h>
#include <sys/dispatch.h>
#include <hw/hwinfo_lookup.h>
#include <devctl/dcmd_all.h>
#include <devctl/dcmd_chr.h>
#include <sys/procmgr.h>

/* ------------------------------------------------------------------ */
/* 16550a register offsets                                            */
/* ------------------------------------------------------------------ */
#define RHR 0                       /* Receive Holding Register */
#define THR 0                       /* Transmit Holding Register */
#define IER 1                       /* Interrupt Enable Register */
#define IER_RX_ENABLE   (1 << 0)
#define IER_TX_ENABLE   (1 << 1)
#define FCR 2                       /* FIFO Control Register */
#define FCR_FIFO_ENABLE (1 << 0)
#define FCR_FIFO_CLEAR  (3 << 1)
#define ISR 2                       /* Interrupt Status Register */
#define LCR 3                       /* Line Control Register */
#define LCR_EIGHT_BITS  (3 << 0)
#define LCR_BAUD_LATCH  (1 << 7)
#define MCR 4                       /* Modem Control Register */
#define MCR_OUT2        (1 << 3)    /* Gate interrupt to bus */
#define LSR 5                       /* Line Status Register */
#define LSR_RX_READY    (1 << 0)
#define LSR_TX_IDLE     (1 << 5)
#define MSR 6                       /* Modem Status Register */

/* PLIC vector base (from init_intrinfo.c) */
#define PLIC_VECTOR_BASE 32

/* RX circular buffer */
#define RXBUF_SIZE 256

/* Pulse code for IST → main thread notification */
#define PULSE_CODE_RX   (_PULSE_CODE_MINAVAIL + 1)

/* ------------------------------------------------------------------ */
/* Driver state                                                       */
/* ------------------------------------------------------------------ */
static volatile uint8_t *uart_base;
static int uart_irq;                /* raw PLIC IRQ number */
static int uart_vector;             /* PLIC_VECTOR_BASE + uart_irq */

static uint8_t rxbuf[RXBUF_SIZE];
static volatile unsigned rx_head;   /* IST writes */
static volatile unsigned rx_tail;   /* main thread reads */

static struct termios ser_termios;
static pid_t ser_pgrp;

static dispatch_t *dpp;
static int pulse_coid;              /* connection for IST → main pulses */

/*
 * Event-driven read: when ser_read finds rxbuf empty, it stashes the
 * rcvid here and returns _RESMGR_NOREPLY.  When rx_pulse_handler
 * subsequently runs (IST delivered a byte), it MsgReplys to this
 * rcvid with the byte and clears the stash.
 *
 * Single-reader design: if a second client read() arrives while a
 * reader is already pending, the second caller gets EBUSY.  For the
 * shell-only use case this is sufficient.
 */
static int pending_rcvid = -1;

/* ------------------------------------------------------------------ */
/* UART register access                                               */
/* ------------------------------------------------------------------ */
static inline uint8_t uart_read(int reg)
{
    return uart_base[reg];
}

static inline void uart_write(int reg, uint8_t val)
{
    uart_base[reg] = val;
}

/* ------------------------------------------------------------------ */
/* Circular buffer helpers                                            */
/* ------------------------------------------------------------------ */
static inline int rxbuf_empty(void)
{
    return rx_head == rx_tail;
}

static int rxbuf_get(void)
{
    if (rxbuf_empty())
        return -1;
    uint8_t c = rxbuf[rx_tail % RXBUF_SIZE];
    rx_tail++;
    return c;
}

static void rxbuf_put(uint8_t c)
{
    unsigned next = rx_head + 1;
    if ((next - rx_tail) <= RXBUF_SIZE) {
        rxbuf[rx_head % RXBUF_SIZE] = c;
        rx_head = next;
    }
    /* else: buffer full, drop character */
}

/* ------------------------------------------------------------------ */
/* UART hardware init                                                 */
/* ------------------------------------------------------------------ */
static void uart_hw_init(unsigned baud)
{
    /* Disable all interrupts */
    uart_write(IER, 0x00);

    /* Set baud rate */
    uart_write(LCR, LCR_BAUD_LATCH);
    unsigned divisor = 115200 / baud;   /* assuming 1.8432 MHz crystal */
    uart_write(0, (uint8_t)(divisor & 0xff));
    uart_write(1, (uint8_t)(divisor >> 8));

    /* 8N1, leave baud latch mode */
    uart_write(LCR, LCR_EIGHT_BITS);

    /* Enable and clear FIFOs */
    uart_write(FCR, FCR_FIFO_ENABLE | FCR_FIFO_CLEAR);

    /* Clear any stale interrupt conditions (Linux serial8250 pattern).
     * Read LSR, RHR, IIR, MSR to deassert the interrupt line so the
     * PLIC can detect the next edge/level transition. */
    (void)uart_read(LSR);
    (void)uart_read(RHR);
    (void)uart_read(ISR);
    (void)uart_read(MSR);

    /* Enable OUT2 to gate interrupt output to the PLIC */
    uart_write(MCR, MCR_OUT2);

    /* Enable RX interrupt (TX stays polled) */
    uart_write(IER, IER_RX_ENABLE);

    /* Clear again after enabling (Linux does this twice) */
    (void)uart_read(LSR);
    (void)uart_read(RHR);
    (void)uart_read(ISR);
    (void)uart_read(MSR);
}

/* ------------------------------------------------------------------ */
/* IST (Interrupt Service Thread)                                     */
/* ------------------------------------------------------------------ */
static void *ist_thread(void *arg)
{
    int iid;
    (void)arg;

    /* Gain I/O privilege */
    if (ThreadCtl(QRV_TCTL_IO, 0) == -1) {
        dbgprint("devc-ser8250: ThreadCtl IO failed\n", 34);
        return NULL;
    }

    /* Attach to the UART interrupt */
    iid = InterruptAttachThread(uart_vector, 0);
    if (iid == -1) {
        dbgprint("devc-ser8250: InterruptAttachThread failed\n", 43);
        return NULL;
    }

    /* Unmask the interrupt for the first wait — InterruptAttachThread
     * leaves it masked until the first InterruptUnmask call. */
    InterruptUnmask(uart_vector, iid);

    for (;;) {
        /* Block until UART interrupt fires */
        InterruptWait(0, NULL);

        /* Drain UART RX FIFO into circular buffer */
        while (uart_read(LSR) & LSR_RX_READY) {
            rxbuf_put(uart_read(RHR));
        }

        /* Notify main thread that data is available */
        MsgSendPulse(pulse_coid, 10, PULSE_CODE_RX, 0);

        /* Re-enable the interrupt */
        InterruptUnmask(uart_vector, iid);
    }

    return NULL;
}

/* ------------------------------------------------------------------ */
/* Resource manager handlers                                          */
/* ------------------------------------------------------------------ */
static int ser_open(resmgr_context_t *ctp, io_open_t *msg,
                    void *handle, void *extra)
{
    (void)handle;
    (void)extra;
    if (resmgr_open_bind(ctp, (void *)(uintptr_t)msg->connect.ioflag, 0) == -1)
        return errno;
    return EOK;
}

/* ------------------------------------------------------------------ */
/* TX helpers                                                         */
/* ------------------------------------------------------------------ */
static inline void tx_byte(uint8_t c)
{
    while (!(uart_read(LSR) & LSR_TX_IDLE));
    uart_write(THR, c);
}

static void tx_str(const char *s)
{
    for (; *s; s++)
        tx_byte((uint8_t)*s);
}

/* ------------------------------------------------------------------ */
/* Line discipline                                                    */
/*                                                                    */
/* In canonical mode (c_lflag & ICANON), accumulate a line in linebuf */
/* and only release it to the reader when a line terminator arrives.  */
/* VERASE (and DEL, for terminal-emulator compatibility) pops a char  */
/* from the line buffer and echoes "\b \b" if ECHOE is set.           */
/* VKILL erases the whole partial line.                               */
/*                                                                    */
/* In raw mode (ICANON clear), bytes pass straight from the IST's     */
/* circular rxbuf into cooked_rxbuf with no editing.                  */
/* ------------------------------------------------------------------ */
#define LINEBUF_SIZE     256
#define COOKED_BUF_SIZE  512

static uint8_t  linebuf[LINEBUF_SIZE];
static unsigned linebuf_len;

static uint8_t  cooked_rxbuf[COOKED_BUF_SIZE];
static volatile unsigned cooked_head;
static volatile unsigned cooked_tail;

static inline int cooked_empty(void)
{
    return cooked_head == cooked_tail;
}

static void cooked_put(uint8_t c)
{
    unsigned next = cooked_head + 1;
    if ((next - cooked_tail) <= COOKED_BUF_SIZE) {
        cooked_rxbuf[cooked_head % COOKED_BUF_SIZE] = c;
        cooked_head = next;
    }
    /* else: cooked buffer full, drop */
}

static int cooked_get(void)
{
    if (cooked_empty())
        return -1;
    uint8_t c = cooked_rxbuf[cooked_tail % COOKED_BUF_SIZE];
    cooked_tail++;
    return c;
}

static void echo_char(int c)
{
    if (c == '\n') {
        tx_byte('\r');
        tx_byte('\n');
    } else if (c >= ' ' && c < 0x7F) {
        tx_byte((uint8_t)c);
    }
    /* control chars (other than '\n') and DEL: don't render */
}

/*
 * Process a single raw byte from the UART.  Updates linebuf in
 * canonical mode, and pushes ready-for-delivery bytes into
 * cooked_rxbuf.  Echoes via the UART when ECHO/ECHOE is set.
 */
static void process_input_byte(int c)
{
    /* ICRNL: convert CR to NL on input */
    if ((ser_termios.c_iflag & ICRNL) && c == '\r')
        c = '\n';

    if (!(ser_termios.c_lflag & ICANON)) {
        /* Raw — echo (if asked) and deliver immediately. */
        if (ser_termios.c_lflag & ECHO)
            echo_char(c);
        cooked_put((uint8_t)c);
        return;
    }

    /* Canonical mode. */
    uint8_t verase = ser_termios.c_cc[VERASE];
    uint8_t vkill  = ser_termios.c_cc[VKILL];

    /* Backspace: accept VERASE plus both ASCII BS (0x08) and DEL
     * (0x7F).  Different terminals send different bytes for the
     * Backspace key; treating both as erase covers them all. */
    if (c == verase || c == 0x08 || c == 0x7F) {
        if (linebuf_len > 0) {
            linebuf_len--;
            if (ser_termios.c_lflag & ECHOE)
                tx_str("\b \b");
            else if (ser_termios.c_lflag & ECHO)
                tx_byte('\b');
        }
        return;
    }
    if (c == vkill) {
        while (linebuf_len > 0) {
            if (ser_termios.c_lflag & (ECHOE | ECHOK))
                tx_str("\b \b");
            linebuf_len--;
        }
        return;
    }
    if (c == '\n') {
        if (linebuf_len < LINEBUF_SIZE)
            linebuf[linebuf_len++] = '\n';
        if (ser_termios.c_lflag & ECHO)
            echo_char('\n');
        /* Release the whole line to the reader. */
        for (unsigned i = 0; i < linebuf_len; i++)
            cooked_put(linebuf[i]);
        linebuf_len = 0;
        return;
    }

    /* Regular printable / control char other than the editing ones. */
    if (linebuf_len < LINEBUF_SIZE - 1) {
        linebuf[linebuf_len++] = (uint8_t)c;
        if (ser_termios.c_lflag & ECHO)
            echo_char(c);
    }
    /* else: line buffer full — drop further input until VERASE/VKILL/\n */
}

/*
 * Pull the next byte ready for the reader.  Drains any pending raw
 * bytes through the line discipline first; returns -1 if nothing is
 * ready (canonical mode with an in-progress line, or empty buffer).
 */
static int cooked_rxbuf_get(void)
{
    int c;
    while ((c = rxbuf_get()) >= 0)
        process_input_byte(c);
    return cooked_get();
}

static int ser_read(resmgr_context_t *ctp, io_read_t *msg, void *ocb)
{
    unsigned ioflag = (unsigned)(uintptr_t)ocb;
    int c;

    if (!(ioflag & _IO_FLAG_RD))
        return EBADF;

    if (msg->i.xtype & _IO_XFLAG_NONBLOCK)
        ioflag |= O_NONBLOCK;
    if (msg->i.xtype & _IO_XFLAG_BLOCK)
        ioflag &= ~(unsigned)O_NONBLOCK;

    switch (msg->i.xtype & _IO_XTYPE_MASK) {
    case _IO_XTYPE_NONE:
        break;
    default:
        return ENOSYS;
    }

    if (!msg->i.nbytes) {
        _IO_SET_READ_NBYTES(ctp, 0);
        return EOK;
    }

    /* Byte already cooked & ready?  Deliver synchronously. */
    c = cooked_rxbuf_get();
    if (c >= 0) {
        *(char *)msg = (char)c;
        _IO_SET_READ_NBYTES(ctp, 1);
        return _RESMGR_PTR(ctp, msg, 1);
    }

    if (ioflag & O_NONBLOCK)
        return EAGAIN;

    /* Reject overlapping blocking readers — we only track one. */
    if (pending_rcvid != -1)
        return EBUSY;

    /*
     * Reply-block: record the rcvid and return _RESMGR_NOREPLY so the
     * resmgr framework does NOT reply for us.  rx_pulse_handler
     * (driven by the IST's MsgSendPulse) will deliver the byte via
     * MsgReply when one arrives.
     *
     * Race window: the IST may have filled rxbuf and sent its pulse
     * between our first rxbuf_get() above and this assignment; in
     * that case the pulse was delivered with pending_rcvid still -1
     * and the handler did nothing.  Re-check rxbuf after stashing;
     * if a byte is now there, deliver it ourselves and clear the
     * stash.
     */
    pending_rcvid = ctp->rcvid;
    c = cooked_rxbuf_get();
    if (c >= 0) {
        pending_rcvid = -1;
        *(char *)msg = (char)c;
        _IO_SET_READ_NBYTES(ctp, 1);
        return _RESMGR_PTR(ctp, msg, 1);
    }
    return _RESMGR_NOREPLY;
}

static int ser_write(resmgr_context_t *ctp, io_write_t *msg, void *ocb)
{
    unsigned ioflag = (unsigned)(uintptr_t)ocb;

    if (!(ioflag & _IO_FLAG_WR))
        return EBADF;

    switch (msg->i.xtype & _IO_XTYPE_MASK) {
    case _IO_XTYPE_NONE:
        break;
    default:
        return ENOSYS;
    }

    if (msg->i.nbytes > (_Int32t)(ctp->msg_max_size - sizeof msg->i))
        msg->i.nbytes = (_Int32t)(ctp->msg_max_size - sizeof msg->i);

    char *data = (char *)(&msg->i) + sizeof msg->i;
    for (int i = 0; i < msg->i.nbytes; i++) {
        char c = data[i];
        /* ONLCR: prepend CR before NL */
        if ((ser_termios.c_oflag & (OPOST | ONLCR)) == (OPOST | ONLCR) &&
            c == '\n') {
            while (!(uart_read(LSR) & LSR_TX_IDLE));
            uart_write(THR, '\r');
        }
        while (!(uart_read(LSR) & LSR_TX_IDLE));
        uart_write(THR, c);
    }

    _IO_SET_WRITE_NBYTES(ctp, msg->i.nbytes);
    return EOK;
}

static int ser_stat(resmgr_context_t *ctp, io_stat_t *msg, void *ocb)
{
    (void)ocb;
    memset(&msg->o, 0, sizeof msg->o);
    msg->o.st_ino = 100;
    msg->o.st_size = 1;
    msg->o.st_ctime = msg->o.st_mtime = msg->o.st_atime = time(0);
    msg->o.st_mode = 0666 | S_IFCHR;
    msg->o.st_nlink = 1;
    return _RESMGR_PTR(ctp, &msg->o, sizeof msg->o);
}

static int ser_devctl(resmgr_context_t *ctp, io_devctl_t *msg, void *ocb)
{
    union {
        int oflag;
        struct termios tios;
        pid_t pgrp;
    } *data = (void *)(msg + 1);
    unsigned ioflag = (unsigned)(uintptr_t)ocb;
    size_t nbytes = 0;

    switch (msg->i.dcmd) {
    case DCMD_ALL_GETFLAGS:
        data->oflag = (int)(ioflag & ~(unsigned)O_ACCMODE) |
                      (int)((ioflag - 1) & (unsigned)O_ACCMODE);
        nbytes = sizeof data->oflag;
        break;
    case DCMD_ALL_SETFLAGS:
        break;
    case DCMD_CHR_ISATTY:
        break;
    case DCMD_CHR_TCGETATTR:
        memcpy(data, &ser_termios, sizeof(struct termios));
        nbytes = sizeof(struct termios);
        break;
    case DCMD_CHR_TCSETATTR:
    case DCMD_CHR_TCSETATTRD:
    case DCMD_CHR_TCSETATTRF:
        memcpy(&ser_termios, data, sizeof(struct termios));
        break;
    case DCMD_CHR_TCGETPGRP:
        *(pid_t *)data = ser_pgrp;
        nbytes = sizeof(pid_t);
        break;
    case DCMD_CHR_TCSETPGRP:
        ser_pgrp = *(pid_t *)data;
        break;
    case DCMD_CHR_TCGETSID:
        *(pid_t *)data = ser_pgrp;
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

/*
 * Pulse handler for IST RX notification.
 *
 * If a blocking reader is waiting (pending_rcvid != -1) and a byte
 * is available in rxbuf, deliver one byte via MsgReply.  Otherwise
 * the byte stays in rxbuf until the next read().
 */
static int rx_pulse_handler(message_context_t *ctp, int code,
                            unsigned flags, void *handle)
{
    (void)ctp; (void)code; (void)flags; (void)handle;

    if (pending_rcvid == -1)
        return 0;

    int c = cooked_rxbuf_get();
    if (c < 0)
        return 0;

    char reply = (char)c;
    int rcvid = pending_rcvid;
    pending_rcvid = -1;
    MsgReply(rcvid, 1, &reply, 1);
    return 0;
}



/* ------------------------------------------------------------------ */
/* Resmgr function tables                                             */
/* ------------------------------------------------------------------ */
static const resmgr_io_funcs_t ser_io_funcs = {
    _RESMGR_IO_NFUNCS,
    ser_read,
    ser_write,
    0,          /* close_ocb */
    ser_stat,
    0,          /* notify */
    ser_devctl
};

static const resmgr_connect_funcs_t ser_connect_funcs = {
    _RESMGR_CONNECT_NFUNCS,
    ser_open
};

/* ------------------------------------------------------------------ */
/* main                                                               */
/* ------------------------------------------------------------------ */
int main(int argc, char *argv[])
{
    unsigned long phys_addr = 0;
    int irq = -1;
    unsigned baud = 38400;
    int opt;
    pthread_t ist_tid;

    /* Discover UART from syspage hwinfo (populated from FDT) */
    hwi_tag *dev = hwinfo_find_device("ns16550", NULL);
    if (dev) {
        hwi_tag *loc = hwinfo_find_tag_after(dev, HWI_TAG_NAME_location);
        hwi_tag *iv = hwinfo_find_tag_after(dev, HWI_TAG_NAME_irq);
        if (loc) phys_addr = (unsigned long)loc->location.base;
        if (iv)  irq = (int)iv->irq.vector;
    }

    /* Command-line overrides */
    while ((opt = getopt(argc, argv, "b:p:i:")) != -1) {
        switch (opt) {
        case 'b':
            baud = (unsigned)strtoul(optarg, NULL, 0);
            break;
        case 'p':
            phys_addr = strtoul(optarg, NULL, 0);
            break;
        case 'i':
            irq = (int)strtol(optarg, NULL, 0);
            break;
        default:
            dbgprint("usage: devc-ser8250 [-b baud] [-p addr] [-i irq]\n", 50);
            return 1;
        }
    }

    if (phys_addr == 0 || irq < 0) {
        dbgprint("devc-ser8250: no UART found in hwinfo and no -p/-i given\n", 56);
        return 1;
    }

    uart_irq = irq;
    uart_vector = PLIC_VECTOR_BASE + irq;

    /* Map UART MMIO registers */
    uart_base = mmap(0, 0x1000,
                     PROT_READ | PROT_WRITE | PROT_NOCACHE,
                     MAP_PHYS | MAP_SHARED,
                     NOFD, (off_t)phys_addr);
    if (uart_base == MAP_FAILED) {
        dbgprint("devc-ser8250: mmap failed\n", 27);
        return 1;
    }

    /* Initialize UART hardware */
    uart_hw_init(baud);

    /* Default terminal settings */
    ser_termios.c_iflag = ICRNL | BRKINT;
    ser_termios.c_oflag = OPOST | ONLCR;
    ser_termios.c_cflag = CS8 | CREAD | HUPCL;
    ser_termios.c_lflag = ECHO | ECHOE | ECHOK | ICANON | ISIG;
    ser_termios.c_cc[VEOF]   = 0x04;
    ser_termios.c_cc[VEOL]   = 0;
    ser_termios.c_cc[VERASE] = 0x08;
    ser_termios.c_cc[VINTR]  = 0x03;
    ser_termios.c_cc[VKILL]  = 0x15;
    ser_termios.c_cc[VQUIT]  = 0x1c;
    ser_termios.c_cc[VSUSP]  = 0x1a;
    ser_termios.c_cc[VSTART] = 0x11;
    ser_termios.c_cc[VSTOP]  = 0x13;

    /* Create dispatch */
    dpp = dispatch_create();
    if (!dpp) {
        dbgprint("devc-ser8250: dispatch_create failed\n", 37);
        return 1;
    }

    /* Attach resmgr at /dev/ser1 */
    if (resmgr_attach(dpp, NULL, "/dev/ser1", _FTYPE_ANY, 0,
                      &ser_connect_funcs, &ser_io_funcs, NULL) == -1) {
        dbgprint("devc-ser8250: resmgr_attach failed\n", 35);
        return 1;
    }

    /* Create connection for IST → main thread pulses */
    pulse_coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    if (pulse_coid == -1) {
        dbgprint("devc-ser8250: message_connect failed\n", 37);
        return 1;
    }

    /* Register pulse handler */
    pulse_attach(dpp, 0, PULSE_CODE_RX, rx_pulse_handler, NULL);

    /* Spawn IST thread */
    if (pthread_create(&ist_tid, NULL, ist_thread, NULL) != 0) {
        dbgprint("devc-ser8250: pthread_create failed\n", 36);
        return 1;
    }

    /* Detach from parent — we're initialized and ready to serve */
    procmgr_detach(EXIT_SUCCESS);

    /* Enter dispatch loop */
    dispatch_context_t *dctp = dispatch_context_alloc(dpp);
    if (!dctp) {
        dbgprint("devc-ser8250: dispatch_context_alloc failed\n", 45);
        return 1;
    }
    for (;;) {
        dctp = dispatch_block(dctp);
        if (dctp)
            dispatch_handler(dctp);
    }

    return 0;  /* not reached */
}
