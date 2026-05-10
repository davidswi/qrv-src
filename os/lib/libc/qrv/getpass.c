/*
 * getpass(3) — read a password from /dev/tty (or stdin) with echo off.
 *
 * Returns a pointer into a static buffer; subsequent calls overwrite
 * it.  Returns NULL on I/O error.
 *
 * Why open /dev/tty rather than read stdin: a script with stdin
 * redirected from a file should still be able to prompt the user
 * interactively.  If /dev/tty isn't available we fall back to fd 0.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define GETPASS_MAX 128

static char getpass_buf[GETPASS_MAX];

char *
getpass(const char *prompt)
{
    int             tty_fd;
    int             opened_tty = 0;
    int             have_tio   = 0;
    struct termios  saved, raw;
    ssize_t         n;
    size_t          len = 0;
    char            ch;
    FILE           *out;

    /* Where to read from / write the prompt to.  Prefer /dev/tty;
     * fall back to stdin/stderr. */
    tty_fd = open("/dev/tty", O_RDWR | O_NOCTTY);
    if (tty_fd >= 0) {
        opened_tty = 1;
    } else {
        tty_fd = STDIN_FILENO;
    }

    /* Disable echo. */
    if (tcgetattr(tty_fd, &saved) == 0) {
        have_tio = 1;
        raw = saved;
        raw.c_lflag &= (tcflag_t)~(ECHO | ECHONL);
        raw.c_lflag |= ICANON;          /* keep line discipline */
        tcsetattr(tty_fd, TCSAFLUSH, &raw);
    }

    /* Print the prompt to the tty if we have one, otherwise stderr. */
    out = opened_tty ? NULL : stderr;
    if (prompt && *prompt) {
        if (out)
            fputs(prompt, out);
        else
            (void)!write(tty_fd, prompt, strlen(prompt));
    }
    if (out)
        fflush(out);

    /* Read until newline or EOF. */
    while (len + 1 < sizeof(getpass_buf)) {
        n = read(tty_fd, &ch, 1);
        if (n <= 0)                     /* EOF or error */
            break;
        if (ch == '\n' || ch == '\r')
            break;
        getpass_buf[len++] = ch;
    }
    getpass_buf[len] = '\0';

    /* Restore terminal modes BEFORE writing the newline.  Some terminal
     * paths suppress raw writes while line discipline still has the
     * pre-flush settings active (TCSAFLUSH drains output but the order
     * of "write \n" then "tcsetattr" can land the \n on the wrong side
     * of the flush on QRV's tty). */
    if (have_tio)
        tcsetattr(tty_fd, TCSAFLUSH, &saved);

    /* Echo a newline since the user's Enter wasn't echoed.  Route it
     * through the same FILE* used for the prompt when available, so
     * any pending stderr buffering ordering stays consistent. */
    if (out) {
        fputc('\n', out);
        fflush(out);
    } else {
        (void)!write(tty_fd, "\n", 1);
    }

    if (opened_tty)
        close(tty_fd);

    return getpass_buf;
}
