/*
 * QRV getty: open the tty, print a banner, read a login name,
 * hand control to /bin/login.
 *
 * Usage: getty [tty]
 *   With no argument we use STDIN_FILENO (init opened it for us).
 *   With an argument we open it ourselves and dup it onto 0/1/2.
 *
 * No fork/execve — QRV doesn't have those.  We posix_spawn(3) login
 * with the name pre-filled, then wait for it to finish.  A natural
 * "spawn-and-wait" chain replaces the classic "exec chain":
 *   init → getty → login → shell
 *
 * Self-respawn: when the spawned login (and the shell beneath it)
 * exits, getty does NOT exit.  It re-cooks the tty, re-prints the
 * banner, and prompts for a new login.  This avoids needing a
 * respawn clause in init.  When QRV gains virtual consoles a real
 * /usr/conf/inittab + multiple getty instances will replace this.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <ctype.h>
#include <fcntl.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define LOGIN_PATH      "/bin/login"
#define NAME_MAX_LEN    32

extern char **environ;

/*
 * Switch the tty to canonical line-mode with echo on — let the
 * line discipline handle backspace/^U/^C while the user types
 * their login name.  We don't want a private line editor here.
 */
static void
set_cooked(int fd)
{
    struct termios t;

    if (tcgetattr(fd, &t) < 0)
        return;
    t.c_iflag |= ICRNL;
    t.c_iflag &= ~(tcflag_t)(IXON | IGNCR);
    t.c_oflag |= OPOST | ONLCR;
    t.c_lflag |= ICANON | ECHO | ECHOE | ECHOK | ISIG;
    t.c_cflag |= CS8 | CREAD;
    t.c_cc[VERASE] = '\b';
    t.c_cc[VKILL]  = 0x15;          /* ^U */
    t.c_cc[VINTR]  = 0x03;          /* ^C */
    t.c_cc[VEOF]   = 0x04;          /* ^D */
    t.c_cc[VMIN]   = 1;
    t.c_cc[VTIME]  = 0;
    tcsetattr(fd, TCSANOW, &t);
}

/*
 * Read a single short text line from /sys (version, board, ...) into
 * `out`, stripping the trailing '\n'.  Returns the byte count, or 0
 * on any error.
 */
static size_t
slurp_sys(const char *path, char *out, size_t outsz)
{
    int    fd, n;

    if ((fd = open(path, O_RDONLY)) < 0)
        return 0;
    n = (int)read(fd, out, outsz - 1);
    close(fd);
    if (n <= 0)
        return 0;
    out[n] = '\0';
    while (n > 0 && (out[n - 1] == '\n' || out[n - 1] == '\r'))
        out[--n] = '\0';
    return (size_t)n;
}

/*
 * Print a one-shot banner formatted as
 *   QRV <version> (<build-date>) on <board>
 * followed by a blank line.  /sys/version is "<version> <build-date>\n";
 * /sys/board is "<board>\n".  Either source missing degrades gracefully.
 */
static void
banner(void)
{
    char ver[64];
    char board[64];
    char *date;

    if (slurp_sys("/sys/version", ver, sizeof(ver)) > 0) {
        date = strchr(ver, ' ');
        if (date) {
            *date++ = '\0';
            printf("QRV %s (%s)", ver, date);
        } else {
            printf("QRV %s", ver);
        }
    } else {
        fputs("QRV (version unknown)", stdout);
    }
    if (slurp_sys("/sys/board", board, sizeof(board)) > 0)
        printf(" on %s", board);
    fputs("\n\n", stdout);
    fflush(stdout);
}

static int
read_name(char *buf, size_t bufsz)
{
    size_t len;

    if (!fgets(buf, (int)bufsz, stdin))
        return -1;                  /* EOF or error */
    len = strlen(buf);
    while (len && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
        buf[--len] = '\0';
    return (int)len;
}

static int
name_is_valid(const char *name)
{
    /* Reject empty and leading-dash names (the latter would look
     * like an option to /bin/login). */
    if (!*name || name[0] == '-')
        return 0;
    for (const char *p = name; *p; p++) {
        if (!isalnum((unsigned char)*p) && *p != '_' && *p != '.' && *p != '-')
            return 0;
    }
    return 1;
}

int
main(int argc, char *argv[])
{
    int   fd = STDIN_FILENO;
    char  name[NAME_MAX_LEN + 1];
    char *spawn_argv[3];
    pid_t pid;
    int   status;

    if (argc > 1) {
        fd = open(argv[1], O_RDWR);
        if (fd < 0) {
            perror(argv[1]);
            return 1;
        }
        if (fd != 0) dup2(fd, 0);
        if (fd != 1) dup2(fd, 1);
        if (fd != 2) dup2(fd, 2);
        if (fd > 2)  close(fd);
        fd = 0;
    }

    /* Outer loop: one iteration per login session.  After the user's
     * shell exits we come back here and prompt afresh. */
    for (;;) {
        set_cooked(fd);
        banner();

        for (;;) {
            fputs("login: ", stdout);
            fflush(stdout);
            int n = read_name(name, sizeof(name));
            if (n < 0)
                break;              /* EOF — abandon this attempt */
            if (n == 0)
                continue;
            if (!name_is_valid(name)) {
                fputs("invalid login name\n", stdout);
                continue;
            }
            break;
        }
        if (!*name)                  /* EOF before any name typed */
            continue;

        spawn_argv[0] = "login";
        spawn_argv[1] = name;
        spawn_argv[2] = NULL;
        if (posix_spawn(&pid, LOGIN_PATH, NULL, NULL, spawn_argv,
                        environ) != 0) {
            perror(LOGIN_PATH);
            sleep(1);
            continue;
        }
        if (waitpid(pid, &status, 0) < 0) {
            perror("waitpid");
            sleep(1);
        }
        (void)status;
        name[0] = '\0';
    }
    /* unreachable */
}
