/*
 * kprintf.c — Unified kernel printf (startup + kernel, single binary)
 *
 * Full kvsnprintf formatter with width, alignment, and LP64 support.
 * Output goes through a pluggable print_char function pointer,
 * set early by board init (set_print_char).
 *
 * License: Apache 2.0
 */

#include <stdarg.h>
#include "externs.h"
#include <cpu_inline.h>

/*
 * Output character function pointer.
 * Set by set_print_char() during board init (before any kprintf call).
 */
static void dummy_print_char(int c) { (void)c; }
static void (*print_char)(int) = dummy_print_char;

/*
 * Spinlock for serializing kprintf output across CPUs.
 * Zero-initialized, so harmless before SMP is active.
 */
volatile unsigned kprintf_slock;
static int at_bol = 1;      /* at beginning of line — print [cpu] prefix */
int cpunum_ready;            /* set after cpu_set_cpunum; suppresses prefix before that */

#ifdef CONFIG_STALL_DETECTOR
/*
 * Forward-progress sequence counter.  Bumped under kprintf_slock on every
 * output call, so an observer (the stall detector in clock_handler) can
 * detect "no output for N ticks" == likely kernel stall.
 */
volatile unsigned long kprintf_seq;
#endif

/*
 * Disable interrupts BEFORE acquiring the spinlock to prevent
 * priority inversion: if a thread holds kprintf_slock and gets
 * preempted, any other thread (or the same CPU's interrupt handler)
 * spinning on the lock would deadlock on uniprocessor.
 *
 * Per-CPU saved sstatus so SMP kprintf calls don't clobber each other.
 */
static unsigned long kprintf_saved_sstatus[CONFIG_PROCESSORS_MAX];

static inline void kprintf_lock(void)
{
    unsigned long s = r_sstatus();
    w_sstatus(s & ~SSTATUS_SIE);   /* disable interrupts */
    while (__sync_lock_test_and_set(&kprintf_slock, 1))
        __asm__ volatile("" ::: "memory");
    kprintf_saved_sstatus[get_cpunum()] = s;
}

static inline void kprintf_unlock(void)
{
    unsigned long s = kprintf_saved_sstatus[get_cpunum()];
    __sync_lock_release(&kprintf_slock);
    if (s & SSTATUS_SIE)
        w_sstatus(r_sstatus() | SSTATUS_SIE);  /* restore interrupts */
}

/*
 * Print [cpu] prefix if we're at the beginning of a line.
 * Must be called while holding kprintf_slock.
 */
static void emit_prefix(void)
{
    if (at_bol) {
        if (cpunum_ready && num_processors > 1) {
            unsigned cpu = get_cpunum();
            char c = (cpu <= 9) ? (char)('0' + cpu) : (char)('a' + cpu - 10);
            char pfx[] = { '[', c, ']', ' ' };
            scrn_display(pfx, 4);
        }
        at_bol = 0;
    }
}

/*
 * Update at_bol by scanning the last character of the output.
 * Must be called while holding kprintf_slock.
 */
static void update_bol(const char *buf, size_t len)
{
    if (len > 0)
        at_bol = (buf[len - 1] == '\n');
}

void set_print_char(void (*prt)(int))
{
    print_char = prt;
}

void (*get_print_char(void))(int)
{
    return print_char;
}

/*
 * Low-level display: output text via print_char.
 *
 * No \r insertion — the SBI console (OpenSBI) already converts
 * \n to \r\n.  Adding \r here produces double carriage returns.
 */
void scrn_display(const char *text, size_t len)
{
    while (len-- > 0)
        print_char(*text++);
}

void strscrn_display(const char *text)
{
    scrn_display(text, strlen(text));
}

int scrn_poll_key(void)
{
    return cpu_console_getc();
}

void dbug_display(const char *text, size_t len)
{
    if (len == 0)
        len = strlen(text);
    scrn_display(text, len);
}


/*
 * kvsnprintf — full-featured kernel vsnprintf.
 *
 * Supported format specifiers:
 *   %d, %ld     — signed decimal (int / long)
 *   %u, %lu     — unsigned decimal (unsigned / unsigned long)
 *   %x, %lx, %X — hex (unsigned / unsigned long)
 *   %p          — pointer (16 hex digits, zero-padded)
 *   %P          — physical address (paddr_t)
 *   %L          — 64-bit hex, 16-digit zero-padded (QNX compat)
 *   %w          — 16-bit hex, 4-digit zero-padded (QNX compat)
 *   %s          — string (NULL → "(NULL)")
 *   %c          — character
 *   %o          — octal
 *   %b          — binary
 *   %%          — literal %
 *
 * Flags: '-' (left-align), '0' (zero-fill), '*' (dynamic width)
 * Width: numeric (e.g. %16x, %2d)
 */
size_t kvsnprintf(char *buf, size_t buflen, const char *fmt, va_list ap)
{
    size_t len;

    for (buf--, fmt--, len = 0; len < buflen && (*++buf = *++fmt); len++) {
        if (*buf == '%') {
            register char *str = 0;
            char fill = ' ';
            char leadchr = 0;
            int width = 0;
            int left = 0;
            int ignore = 0;
            int longflag = 0;
            size_t strwidth = 0;
            unsigned radix = 0;
            paddr_t value;
            char temp[35];

            do {
                value = 0;
                switch (*++fmt) {
                case '\0':
                    fmt--;
                    /* fall through */
                case '%':
                    str = buf;
                    break;

                case 'd':
                    radix = 10;
                    if (longflag) {
                        long li = va_arg(ap, long);
                        if (li < 0) {
                            leadchr = '-';
                            value = (unsigned long)-li;
                        } else {
                            value = (unsigned long)li;
                        }
                    } else {
                        int i = va_arg(ap, int);
                        if (i < 0) {
                            leadchr = '-';
                            value = (unsigned)-i;
                        } else {
                            value = (unsigned)i;
                        }
                    }
                    break;

                case 'u':
                    radix = 10;
                    value = longflag ? va_arg(ap, unsigned long)
                                     : va_arg(ap, unsigned);
                    break;

                case 'b':
                    radix = 2;
                    value = va_arg(ap, unsigned);
                    break;

                case 'o':
                    radix = 8;
                    value = longflag ? va_arg(ap, unsigned long)
                                     : va_arg(ap, unsigned);
                    break;

                case 'L':
                    /* QNX compat: 64-bit hex, 16-digit zero-padded */
                    width = 16;
                    fill = '0';
                    radix = 16;
                    value = va_arg(ap, uint64_t);
                    break;

                case 'w':
                    /* QNX compat: 16-bit hex, 4-digit zero-padded */
                    width = 4;
                    fill = '0';
                    radix = 16;
                    value = (uint16_t)va_arg(ap, unsigned);
                    break;

                case 'P':
                    radix = 16;
                    value = va_arg(ap, paddr_t);
                    break;

                case 'p':
                    width = sizeof(void *) * 2;
                    fill = '0';
                    radix = 16;
                    value = (uintptr_t)va_arg(ap, void *);
                    break;

                case 'X':
                case 'x':
                    radix = 16;
                    value = longflag ? va_arg(ap, unsigned long)
                                     : va_arg(ap, unsigned);
                    break;

                case 'c':
                    str = temp;
                    str[0] = (char)va_arg(ap, int);
                    str[1] = '\0';
                    strwidth = 1;
                    break;

                case 's':
                    str = va_arg(ap, char *);
                    if (!str) {
                        str = "(NULL)";
                    }
                    break;

                case '-':
                    left = 1;
                    break;

                case '0':
                    fill = *fmt;
                    break;

                case 'l':
                    longflag++;
                    break;

                case '*':
                    width = va_arg(ap, int);
                    if (width < 0) {
                        width = -width;
                        left = 1;
                    }
                    ignore = 1;
                    break;

                default:
                    if (!ignore) {
                        if (*fmt >= '0' && *fmt <= '9') {
                            while (*fmt >= '0' && *fmt <= '9') {
                                width = (width * 10) + *fmt++ - '0';
                            }
                            fmt--;
                            ignore = 1;
                        }
                    }
                    break;
                }
                if (radix) {
                    unsigned shift = (((*fmt == 'X') ? 'A' : 'a') - '9') - 1;
                    paddr_t c;

                    str = &temp[sizeof temp - 1];
                    *str-- = '\0';
                    do {
                        c = value % radix + '0';
                        if (c > '9')
                            c += shift;
                        *str-- = (char)c;
                        value /= radix;
                    } while (value);
                    if (leadchr) {
                        *str = leadchr;
                    } else {
                        str++;
                    }
                    strwidth = (size_t)(&temp[sizeof temp - 1] - str);
                }
            } while (!str);
            if (str != buf) {
                len--;
                buf--;
                if (width) {
                    if (!strwidth) {
                        strwidth = strlen(str);
                    }
                    if ((size_t)width < strwidth) {
                        width = (int)strwidth;
                    }
                    if (!left) {
                        while (++len < buflen && width > strwidth) {
                            *++buf = fill;
                            strwidth++;
                        }
                        len--;
                    }
                }
                for (str--; ++len < buflen && (*++buf = *++str);) {
                    /* nothing to do */
                }
                if (*buf == '\0') {
                    buf--;
                }
                len--;
                while (++len < buflen && width > strwidth) {
                    *++buf = fill;
                    strwidth++;
                }
                len--;
            }
        }
    }
    return len;
}


int kprintf(const char *fmt, ...)
{
    char buffer[256];
    va_list ap;
    size_t len;

    va_start(ap, fmt);
    len = kvsnprintf(buffer, sizeof buffer, fmt, ap);
    kprintf_lock();
    if (buffer[0] != '\n') emit_prefix();
    scrn_display(buffer, len);
    update_bol(buffer, len);
#ifdef CONFIG_STALL_DETECTOR
    kprintf_seq++;
#endif
    kprintf_unlock();
    va_end(ap);
    return (int)len;
}

/*
 * kprintf_raw — output a pre-formatted buffer under kprintf's lock.
 * Used by ker_dbgprint to avoid format-string parsing overhead.
 */
void kprintf_raw(const char *buf, size_t len)
{
    kprintf_lock();
    emit_prefix();
    scrn_display(buf, len);
    update_bol(buf, len);
#ifdef CONFIG_STALL_DETECTOR
    kprintf_seq++;
#endif
    kprintf_unlock();
}

int kdprintf(const char *fmt, ...)
{
    char buffer[256];
    va_list ap;
    size_t len;

    va_start(ap, fmt);
    len = kvsnprintf(buffer, sizeof buffer, fmt, ap);
    kprintf_lock();
    emit_prefix();
    dbug_display(buffer, len);
    update_bol(buffer, len);
    kprintf_unlock();
    va_end(ap);
    return (int)len;
}

int ksprintf(char *buffer, const char *fmt, ...)
{
    va_list ap;
    int len;

    va_start(ap, fmt);
    len = (int)kvsnprintf(buffer, 1000, fmt, ap);
    va_end(ap);
    return len;
}

int ksnprintf(char *buffer, size_t len, const char *fmt, ...)
{
    va_list ap;
    int ret;

    va_start(ap, fmt);
    ret = (int)kvsnprintf(buffer, len, fmt, ap);
    va_end(ap);
    return ret;
}


void crash_halt(const char *fmt, ...)
{
    char buffer[256];
    size_t len;

    if (fmt != NULL) {
        va_list ap;
        va_start(ap, fmt);
        len = kvsnprintf(buffer, sizeof buffer, fmt, ap);
        va_end(ap);
    } else {
        len = (size_t)ksnprintf(buffer, sizeof buffer, "CRASH (no message)\n");
    }
    kprintf_lock();
    emit_prefix();
    scrn_display(buffer, len);
    scrn_display("\r\n", 2);
    at_bol = 1;
    kprintf_unlock();
    cpu_halt();
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(kprintf);
EXPORT_SYMBOL(kprintf_raw);
EXPORT_SYMBOL(ksnprintf);
EXPORT_SYMBOL(crash_halt);
EXPORT_SYMBOL(scrn_display);
EXPORT_SYMBOL(scrn_poll_key);
#endif
