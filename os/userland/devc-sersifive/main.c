/*
 * devc-sersifive — SiFive FU540/FU740 UART serial driver for QRV-OS
 *
 * Target: HiFive Unmatched (FU740).  Also works on FU540 (Unleashed)
 * and anything that exposes the same "sifive,uart0" IP block.
 *
 * User-space resource manager that registers /dev/ser1.  Same
 * architecture as devc-ser8250 (IST + MsgSendPulse + event-driven
 * blocking read) — only the UART register layout differs.
 *
 * Usage: devc-sersifive [-b baud] [-p phys_addr] [-i irq] [-c pclk_hz]
 *
 * Register map (SiFive FU740-C000 manual v1p6, section 16):
 *   0x00 TXDATA — bit 31 = full; bits 7:0 = TX byte
 *   0x04 RXDATA — bit 31 = empty; bits 7:0 = RX byte
 *   0x08 TXCTRL — bit 0 TXEN; bit 1 NSTOP; bits 18:16 TXCNT
 *   0x0C RXCTRL — bit 0 RXEN;                bits 18:16 RXCNT
 *   0x10 IE     — bit 0 TXWM; bit 1 RXWM
 *   0x14 IP     — bit 0 TXWM; bit 1 RXWM
 *   0x18 DIV    — baud divisor: PCLK / baud - 1 on FU740
 *                 (the 16× oversampling is internal — do NOT multiply
 *                  by 16 in the divisor, contrary to the 8250 rule)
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
/* SiFive UART register offsets (32-bit accesses)                     */
/* ------------------------------------------------------------------ */
#define SIFIVE_TXDATA       0x00
#define SIFIVE_RXDATA       0x04
#define SIFIVE_TXCTRL       0x08
#define SIFIVE_RXCTRL       0x0C
#define SIFIVE_IE           0x10
#define SIFIVE_IP           0x14
#define SIFIVE_DIV          0x18

#define TXDATA_FULL         (1u << 31)
#define RXDATA_EMPTY        (1u << 31)
#define DATA_MASK           0xffu

#define TXCTRL_TXEN         (1u << 0)
#define TXCTRL_NSTOP        (1u << 1)        /* 0 = 1 stop bit, 1 = 2 */
#define TXCTRL_TXCNT_SHIFT  16
#define RXCTRL_RXEN         (1u << 0)
#define RXCTRL_RXCNT_SHIFT  16

#define IE_TXWM             (1u << 0)
#define IE_RXWM             (1u << 1)

/* PLIC vector base (matches init_intrinfo.c) */
#define PLIC_VECTOR_BASE    32

/* RX circular buffer */
#define RXBUF_SIZE          256

/* Pulse code for IST → main thread notification */
#define PULSE_CODE_RX       (_PULSE_CODE_MINAVAIL + 1)

/* ------------------------------------------------------------------ */
/* Driver state                                                       */
/* ------------------------------------------------------------------ */
static volatile uint32_t *uart_base;
static int uart_irq;
static int uart_vector;

static uint8_t rxbuf[RXBUF_SIZE];
static volatile unsigned rx_head;
static volatile unsigned rx_tail;

static struct termios ser_termios;
static pid_t ser_pgrp;

static dispatch_t *dpp;
static int pulse_coid;

/* Event-driven blocking read — see devc-ser8250/main.c for rationale. */
static int pending_rcvid = -1;

/* ------------------------------------------------------------------ */
/* UART register access (32-bit)                                      */
/* ------------------------------------------------------------------ */
static inline uint32_t uart_rd(unsigned off)
{
    return uart_base[off / 4];
}

static inline void uart_wr(unsigned off, uint32_t val)
{
    uart_base[off / 4] = val;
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
static void uart_hw_init(unsigned baud, unsigned pclk_hz, int set_baud)
{
    /* Disable interrupts while we program the peripheral */
    uart_wr(SIFIVE_IE, 0);

    /*
     * DIV register.  By default we INHERIT whatever the bootloader
     * programmed — on real hardware the user's terminal, U-Boot and
     * OpenSBI's console are all running at that baud, and reprogramming
     * with a wrong PCLK guess instantly corrupts kernel SBI output.
     *
     * Only touch DIV when the user explicitly supplied BOTH -b and -c
     * (set_baud != 0) so we know the inputs to the formula are real.
     *
     *     F_baud = F_in / (DIV + 1)
     *
     * 16× oversampling is internal to the peripheral — do NOT multiply
     * by 16 here (contrary to the 8250 convention).  Matches U-Boot's
     * sifive_serial and Linux drivers/tty/serial/sifive.c.
     */
    if (set_baud) {
        uint32_t div = pclk_hz / baud;
        if (div > 0) div -= 1;
        uart_wr(SIFIVE_DIV, div);
    }

    /* 1 stop bit, watermark = 1 (interrupt as soon as TX FIFO has room) */
    uart_wr(SIFIVE_TXCTRL, TXCTRL_TXEN | (1u << TXCTRL_TXCNT_SHIFT));

    /* RX enabled, watermark = 0 (interrupt as soon as a byte arrives) */
    uart_wr(SIFIVE_RXCTRL, RXCTRL_RXEN | (0u << RXCTRL_RXCNT_SHIFT));

    /* Drain any garbage left in the RX FIFO from the bootloader */
    while (!(uart_rd(SIFIVE_RXDATA) & RXDATA_EMPTY))
        ;

    /* Enable RX watermark interrupt */
    uart_wr(SIFIVE_IE, IE_RXWM);
}

/* ------------------------------------------------------------------ */
/* Polled TX helper — used by write() and cook_and_echo().            */
/* SiFive TX FIFO is 8 bytes deep.  If full, we spin on TXDATA_FULL.  */
/* ------------------------------------------------------------------ */
static inline void uart_putc(uint8_t c)
{
    while (uart_rd(SIFIVE_TXDATA) & TXDATA_FULL)
        ;
    uart_wr(SIFIVE_TXDATA, c);
}

/* ------------------------------------------------------------------ */
/* IST (Interrupt Service Thread)                                     */
/* ------------------------------------------------------------------ */
static void *ist_thread(void *arg)
{
    int iid;
    (void)arg;

    if (ThreadCtl(QRV_TCTL_IO, 0) == -1) {
        dbgprint("devc-sersifive: ThreadCtl IO failed\n", 37);
        return NULL;
    }

    iid = InterruptAttachThread(uart_vector, 0);
    if (iid == -1) {
        dbgprint("devc-sersifive: InterruptAttachThread failed\n", 46);
        return NULL;
    }

    InterruptUnmask(uart_vector, iid);

    for (;;) {
        InterruptWait(0, NULL);

        /* Drain the RX FIFO */
        for (;;) {
            uint32_t r = uart_rd(SIFIVE_RXDATA);
            if (r & RXDATA_EMPTY)
                break;
            rxbuf_put((uint8_t)(r & DATA_MASK));
        }

        MsgSendPulse(pulse_coid, 10, PULSE_CODE_RX, 0);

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
    uart_putc(c);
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
}

static void process_input_byte(int c)
{
    if ((ser_termios.c_iflag & ICRNL) && c == '\r')
        c = '\n';

    if (!(ser_termios.c_lflag & ICANON)) {
        if (ser_termios.c_lflag & ECHO)
            echo_char(c);
        cooked_put((uint8_t)c);
        return;
    }

    uint8_t verase = ser_termios.c_cc[VERASE];
    uint8_t vkill  = ser_termios.c_cc[VKILL];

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
        for (unsigned i = 0; i < linebuf_len; i++)
            cooked_put(linebuf[i]);
        linebuf_len = 0;
        return;
    }

    if (linebuf_len < LINEBUF_SIZE - 1) {
        linebuf[linebuf_len++] = (uint8_t)c;
        if (ser_termios.c_lflag & ECHO)
            echo_char(c);
    }
}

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

    c = cooked_rxbuf_get();
    if (c >= 0) {
        *(char *)msg = (char)c;
        _IO_SET_READ_NBYTES(ctp, 1);
        return _RESMGR_PTR(ctp, msg, 1);
    }

    if (ioflag & O_NONBLOCK)
        return EAGAIN;

    if (pending_rcvid != -1)
        return EBUSY;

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
        if ((ser_termios.c_oflag & (OPOST | ONLCR)) == (OPOST | ONLCR) &&
            c == '\n') {
            uart_putc('\r');
        }
        uart_putc((uint8_t)c);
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
    0,
    ser_stat,
    0,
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
    unsigned baud = 115200;
    unsigned pclk_hz = 0;    /* must be supplied via -c to actually program DIV */
    int set_baud = 0;        /* 1 when the user explicitly requested a baud change */
    int opt;
    pthread_t ist_tid;

    /* Discover from hwinfo (published by arch_init.c under "sifive-uart"). */
    hwi_tag *dev = hwinfo_find_device("sifive-uart", NULL);
    if (dev) {
        hwi_tag *loc = hwinfo_find_tag_after(dev, HWI_TAG_NAME_location);
        hwi_tag *iv  = hwinfo_find_tag_after(dev, HWI_TAG_NAME_irq);
        if (loc) phys_addr = (unsigned long)loc->location.base;
        if (iv)  irq       = (int)iv->irq.vector;
    }

    while ((opt = getopt(argc, argv, "b:p:i:c:")) != -1) {
        switch (opt) {
        case 'b':
            baud = (unsigned)strtoul(optarg, NULL, 0);
            set_baud = 1;
            break;
        case 'p':
            phys_addr = strtoul(optarg, NULL, 0);
            break;
        case 'i':
            irq = (int)strtol(optarg, NULL, 0);
            break;
        case 'c':
            pclk_hz = (unsigned)strtoul(optarg, NULL, 0);
            break;
        default:
            dbgprint("usage: devc-sersifive [-b baud] [-p addr] [-i irq] [-c pclk]\n", 63);
            return 1;
        }
    }

    if (phys_addr == 0 || irq < 0) {
        /* No SiFive UART on this platform — silent exit so the init
         * script can start both serial drivers and let each find its
         * own hardware. */
        return 0;
    }

    uart_irq = irq;
    uart_vector = PLIC_VECTOR_BASE + irq;

    uart_base = mmap(0, 0x1000,
                     PROT_READ | PROT_WRITE | PROT_NOCACHE,
                     MAP_PHYS | MAP_SHARED,
                     NOFD, (off_t)phys_addr);
    if (uart_base == MAP_FAILED) {
        dbgprint("devc-sersifive: mmap failed\n", 29);
        return 1;
    }

    /* Only reprogram the baud when the user explicitly supplied BOTH
     * -b (target baud) and -c (peripheral clock).  Otherwise inherit
     * whatever U-Boot/OpenSBI already programmed — that is the rate
     * the terminal (and the kernel's SBI console on the same UART)
     * are currently running at. */
    uart_hw_init(baud, pclk_hz, set_baud && pclk_hz != 0);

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

    dpp = dispatch_create();
    if (!dpp) {
        dbgprint("devc-sersifive: dispatch_create failed\n", 40);
        return 1;
    }

    if (resmgr_attach(dpp, NULL, "/dev/ser1", _FTYPE_ANY, 0,
                      &ser_connect_funcs, &ser_io_funcs, NULL) == -1) {
        dbgprint("devc-sersifive: resmgr_attach failed\n", 38);
        return 1;
    }

    pulse_coid = message_connect(dpp, MSG_FLAG_SIDE_CHANNEL);
    if (pulse_coid == -1) {
        dbgprint("devc-sersifive: message_connect failed\n", 40);
        return 1;
    }

    pulse_attach(dpp, 0, PULSE_CODE_RX, rx_pulse_handler, NULL);

    if (pthread_create(&ist_tid, NULL, ist_thread, NULL) != 0) {
        dbgprint("devc-sersifive: pthread_create failed\n", 39);
        return 1;
    }

    procmgr_detach(EXIT_SUCCESS);

    dispatch_context_t *dctp = dispatch_context_alloc(dpp);
    if (!dctp) {
        dbgprint("devc-sersifive: dispatch_context_alloc failed\n", 47);
        return 1;
    }
    for (;;) {
        dctp = dispatch_block(dctp);
        if (dctp)
            dispatch_handler(dctp);
    }

    return 0;
}
