/*
 * esh — Embedded shell for QRV-OS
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

#include <sys/qrv_ident.h>
QRV_IDENT(QRV_TYPE_EXEC, 0, 1);

#define CAN_PRETEND_LOGIN

#include <dirent.h>
#include <stdio.h>
#include <errno.h>
#include <fnmatch.h>
#include <string.h>
#include <malloc.h>
#include <unistd.h>
#include <fcntl.h>
#include <process.h>
#include <signal.h>
#include <termios.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <ctype.h>
#include <spawn.h>
#include <libgen.h>
#include <limits.h>
#include <minmax.h>
#include <sys/sysmgr.h>

extern char **environ;

#define MAX_LINELEN     1200
#define MAX_TOKENLEN    8000
#define MAX_TOKENS      800
#define MAX_LINES       10
#define MAX_ALIAS       20

#define CSI_KEY         0x9b
#define UP_KEY          'A'
#define DN_KEY          'B'

/* Global variables */
char cmdline[MAX_LINELEN];
char *tokenv[MAX_TOKENS];
#if MAX_TOKENLEN > PATH_MAX
char tokenbuf[MAX_TOKENLEN];
#else
char tokenbuf[PATH_MAX];
#endif
int tokenc;
int back;
int execing;
int laststat;
int super;
int iov[3];
int pfds[2];
int debug;
int piping;
FILE *infp;

struct inheritance inherit;

static int login;
static int recall_lineno;
static char recall_buf[MAX_LINES][MAX_LINELEN];
static char *alias[MAX_ALIAS];
static FILE *stackfp[8];
static int stackindex;

long stackmax;

/* Options */
int do_restrict;
int verbose;
int interactive;
int optc;


int
redir_space(char *s)
{
    if (*s == '<' || *s == '>' || (*s == '2' && *(s + 1) == '>')) {
        while (*++s == '>' || *s == '<')
            ;
        return *s == '\0';
    }
    return 0;
}


/*
 * Take a cmdline and tokenize it into another buffer with an argv
 * array pointing to each token.
 */
int
tokenize(char *cmd)
{
    int err;
    unsigned n;
    char *s1, *s2, quoting, pattern, next;

    iov[0] = iov[1] = iov[2] = -1;

    debug = 0;
    stackmax = 0;
    piping = 0;

    if (pfds[0]) {
        piping = 1;
        iov[0] = pfds[0];
        pfds[0] = 0;
    }

    err = 0; n = 0; back = 0;
    for (s1 = cmd, s2 = tokenbuf; *s1; ++s1) {
        if (*s1 == ' ')
            continue;

        tokenv[n] = s2;
      getarg:
        quoting = pattern = 0;

        while ((next = *s1) && (quoting || next != ' ')) {
            if ((!quoting && next == '\\') && *(s1 + 1)) {
                *s2++ = *++s1;
            } else if (!quoting && next == '$') {
                char *s_dollar = s1;
                char *s3, term;
                int get_laststat = 0;
                term = ' ';
                if (*++s1 == '{') {
                    term = '}';
                    ++s1;
                }
                if (*s1 == '?') {
                    s3 = s1;
                    s1++;
                    get_laststat = 1;
                } else {
                    for (s3 = s1; *s1 && *s1 != term; ++s1) {
                        if (!isalnum(*s1) && *s1 != '_')
                            break;
                    }
                }
                if ((term == '}' && *s1 != term) || s1 == s3) {
                    size_t dlen = (size_t)(s1 - s_dollar);
                    memcpy(s2, s_dollar, dlen);
                    s2 += dlen;
                } else {
                    if (get_laststat)
                        s2 += sprintf(s2, "%d", laststat);
                    else {
                        char saved = *s1;
                        *s1 = 0;
                        if ((s3 = getenv(s3))) {
                            strcpy(s2, s3);
                            s2 += strlen(s3);
                        }
                        *s1 = saved;
                    }
                    if (term == '}')
                        s1++;
                }
                s1--;
            } else if ((next == '"') || (next == 39)) {
                quoting = !quoting;
            } else {
                *s2++ = next;
                if (!quoting && (next == '*' || next == '?'))
                    pattern = 1;
            }
            if (next)
                ++s1;
        }

        *s2 = '\0';

        /* Check for space after redirection */
        if (redir_space(tokenv[n])) {
            ++s1;
            goto getarg;
        }
        ++s2;

        /* stackmax flags */
        if (n == 0 && strncmp(tokenv[n], "-S", 2) == 0) {
            stackmax = atoi(&tokenv[n][2]);
            s2 = tokenv[n];
        }

        /* debug flags */
        else if (n == 0 && strcmp(tokenv[n], "-D") == 0) {
            s2 = tokenv[n];
            debug |= SPAWN_DEBUG;
        }

        /* hold process */
        else if (n == 0 && strcmp(tokenv[n], "-H") == 0) {
            s2 = tokenv[n];
            debug |= SPAWN_HOLD;
        }

        /* IO redirection */
        else if (strcmp(tokenv[n], "&") == 0) {
            s2 = tokenv[n];
            ++back;
        }

        else if (tokenv[n][0] == '<' && iov[0] == -1) {
            s2 = tokenv[n];
            if ((iov[0] = open(s2 + 1, O_RDONLY)) == -1) {
                err = errno;
                break;
            }
        }

        else if (tokenv[n][0] == '>' && iov[1] == -1) {
            s2 = tokenv[n];
            iov[1] = (tokenv[n][1] == '>') ?
                open(s2 + 2, O_WRONLY | O_APPEND | O_CREAT, 0666) :
                creat(s2 + 1, 0666);
            if (iov[1] == -1) {
                err = errno;
                break;
            }
        }

        else if (tokenv[n][0] == '2' && tokenv[n][1] == '>' && iov[2] == -1) {
            s2 = tokenv[n];
            iov[2] = (tokenv[n][2] == '>') ?
                open(s2 + 3, O_WRONLY | O_APPEND | O_CREAT, 0666) :
                creat(s2 + 2, 0666);
            if (iov[2] == -1) {
                err = errno;
                break;
            }
        }

        /* Pipe */
        else if (tokenv[n][0] == '|') {
            if (pipe(pfds)) {
                err = errno;
                break;
            }
            iov[1] = pfds[1];
            pfds[1] = 0;
            back = 1;
            optc = 1;

            strcpy(cmd, &tokenv[n][1]);
            strcat(cmd, s1);
            break;
        }

        /* Filename expansion */
        else if (pattern) {
            DIR *dirp;
            struct dirent *dp;
            char *stem = ".", *pat, gotone = 0;

            if ((pat = strrchr(tokenv[n], '/'))) {
                *pat++ = '\0';
                stem = tokenv[n];
            } else {
                pat = tokenv[n];
            }

            if ((dirp = opendir(stem)) == NULL) {
                err = errno;
                break;
            }

            while ((dp = readdir(dirp))) {
                if (dp->d_name[0] == '.')
                    continue;
                if (fnmatch(pat, dp->d_name, 1) == 0) {
                    size_t tlen;
                    tlen = strlen(stem) + strlen(dp->d_name) + 2;
                    if ((n < MAX_TOKENS) &&
                        (s2 + tlen <= (tokenbuf + sizeof(tokenbuf)))) {
                        tokenv[n++] = strcpy(s2, stem);
                        strcat(s2, "/");
                        strcat(s2, dp->d_name);
                        s2 += tlen;
                        gotone = 1;
                    } else {
                        errno = E2BIG;
                        err = errno;
                        break;
                    }
                }
            }
            closedir(dirp);

            if (gotone == 0) {
                tokenv[n++] = strcpy(s2, pat);
                s2 += strlen(s2) + 1;
            }
        } else {
            ++n;
        }

        if (*s1 == '\0')
            --s1;
    }

    tokenv[n] = NULL;
    tokenc = (int)n;

    return err;
}

int
stack(char *path)
{
    FILE *fp;

    if ((fp = fopen(path, "r")) == NULL) {
        fprintf(stderr, "%s: %s\n", strerror(errno), path);
        return -1;
    }

    stackfp[stackindex++] = infp;
    infp = fp;
    return 0;
}


char *
recall_line(int c, char *buf)
{
    if ((c == UP_KEY && recall_lineno < MAX_LINES - 1) ||
        (c == DN_KEY && recall_lineno > 1))
        recall_lineno += (c == UP_KEY) ? 1 : -1;

    strcpy(buf, recall_buf[MAX_LINES - recall_lineno]);

    /* NYI: tcinject not yet supported by devtext */
    return buf;
}


int
aliascmd(char *cmd, int query)
{
    int i;
    char *ap, *cp, *dp;

    for (i = 0; i < MAX_ALIAS; ++i) {
        if (alias[i] == NULL)
            continue;
        for (ap = alias[i], cp = cmd; *ap && *ap == *cp; ++ap, ++cp)
            if (query && *ap == '=')
                return i;

        if (*ap == '=' && (*cp == '\0' || *cp == ' ')) {
            ++ap;
            strcpy(cmd, cp);
            i = (int)strlen(cmd);
            for (cp = cmd + i, dp = cp + strlen(ap); i-- >= 0; --cp, --dp)
                *dp = *cp;
            memcpy(cmd, ap, strlen(ap));
            break;
        }
    }

    return i;
}


/*
 * Handle a bunch of local commands.
 */
int
localcmd(void)
{
    char **argv = tokenv;
    int n;

    if (argv[0] == NULL || strlen(argv[0]) == 0)
        return EOK;

    if (strcmp(argv[0], "alias") == 0) {
        if (argv[1] == NULL) {
            for (n = 0; n < MAX_ALIAS; ++n)
                if (alias[n])
                    printf("%s\n", alias[n]);
            return EOK;
        }

        if ((n = aliascmd(argv[1], 1)) == MAX_ALIAS)
            for (n = 0; n < MAX_ALIAS; ++n)
                if (alias[n] == NULL)
                    break;

        if (n >= MAX_ALIAS)
            return ENOMEM;

        if (alias[n])
            free(alias[n]);

        alias[n] = strdup(argv[1]);
        return EOK;
    }

    if (strcmp(argv[0], "cd") == 0) {
        if (argv[1] == NULL && (argv[1] = getenv("HOME")) == NULL)
            return ENOENT;
        if (chdir(argv[1]) == -1)
            return errno;
        return EOK;
    }

    if (strcmp(argv[0], "exec") == 0) {
        if (do_restrict && strchr(argv[1], '/'))
            return EPERM;
        execing = 1;

        if (argv[1] == NULL)
            return EINVAL;
        for (n = 0; n < tokenc; ++n)
            tokenv[n] = tokenv[n + 1];
        if (tokenv[0] == NULL)
            return EINVAL;
        --tokenc;
        return -1;
    }

    if (strcmp(argv[0], "exit") == 0)
        exit(argv[1] ? atoi(argv[1]) : laststat);

    if (strcmp(argv[0], "export") == 0) {
        if (argv[1] == NULL || argv[1][0] == '-')
          dump_env:
            for (n = 0; environ[n]; ++n)
                printf("%s\n", environ[n]);
        else {
            if (do_restrict)
                return EPERM;
            putenv(strdup(argv[1]));
        }
        return EOK;
    }

    if (strcmp(argv[0], "set") == 0) {
        if (argv[1]) {
            if (argv[1][0] == '-')
                verbose = strchr(argv[1], 'v') != 0;
            return EOK;
        } else {
            goto dump_env;
        }
    }

    if (strcmp(argv[0], "unset") == 0) {
        if (do_restrict)
            return EPERM;
        unsetenv(argv[1]);
        return EOK;
    }

    if (strcmp(argv[0], "pwd") == 0) {
        if (getcwd(cmdline, PATH_MAX) == NULL)
            return errno;
        printf("%s\n", cmdline);
        return EOK;
    }

    if (strcmp(argv[0], "echo") == 0 || strcmp(argv[0], "print") == 0) {
        for (n = 1; argv[n]; ++n)
            printf("%s%s", n > 1 ? " " : "", argv[n]);
        printf("\n");
        return EOK;
    }

    if (strcmp(argv[0], "reopen") == 0) {
        int save;
        const char *path = argv[1] ? argv[1] : "/dev/console";

        if (do_restrict)
            return EPERM;

        /* If a device path is given, update the system console symlink
         * so that future processes also use it. */
        if (argv[1])
            sysmgr_console_set(argv[1]);

        save = dup(0);
        close(0);
        if (open(path, O_RDWR) == -1) {
            dup(save);
            printf("Unable to reopen %s\n", path);
        } else {
            close(1);
            dup(0);
            close(2);
            dup(0);
        }

        if (save > 2)
            close(save);

        return EOK;
    }

    if (strcmp(argv[0], ".") == 0) {
        if (argv[1] == NULL)
            return ENOEXEC;
        if (stack(argv[1]) != 0)
            return errno;
        fcntl(fileno(infp), F_SETFD, FD_CLOEXEC);
        return EOK;
    }

    if (strcmp(argv[0], "kill") == 0) {
        int ksig = SIGTERM;
        char **karg = &argv[1];
        if (*karg && (*karg)[0] == '-') {
            ksig = atoi(*karg + 1);
            karg++;
        }
        if (!*karg)
            return ESRCH;
        return kill((pid_t)atoi(*karg), ksig) == -1 ? errno : EOK;
    }

    if (strcmp(argv[0], "ontty") == 0) {
        inherit.flags |= SPAWN_SETSID | SPAWN_SETGROUP | SPAWN_TCSETPGROUP;
        inherit.pgroup = SPAWN_NEWPGROUP;

        if ((iov[0] = iov[1] = iov[2] = open(argv[1], O_RDWR)) == -1)
            return errno;
        for (n = 0; n < tokenc - 1; ++n)
            tokenv[n] = tokenv[n + 2];
        tokenc -= 2;
        back = 1;
        return -1;
    }

    /* Check for restricted executables */
    if (do_restrict && strchr(argv[0], '/'))
        return EPERM;

    return -1;
}


/*
 * Return a null terminated command line with the trailing \n removed.
 * Lines which are too long are consumed and ignored with a warning.
 */
int
fgetline(unsigned char *rbuff, int n, FILE *stream)
{
    int c = 0;
    unsigned char *cs;

    cs = rbuff;
    recall_lineno = 0;
    while (--n > 0) {
        c = getc(stream);
        if (c == EOF && cs == rbuff)
            return -1;
        if (c == '\b' || c == 0x7f) {
            /* backspace / DEL: erase last character */
            if (cs > rbuff) {
                cs--;
                fputs("\b \b", stdout);
                fflush(stdout);
            }
        } else if (c != EOF && c != '\n') {
            *cs++ = (unsigned char)c;
        } else {
            *cs = '\0';
            if ((cs > rbuff) &&
                strcmp(recall_buf[MAX_LINES - 1], (char *)rbuff) != 0) {
                memcpy(recall_buf[0], recall_buf[1],
                    (MAX_LINES - 1) * sizeof(recall_buf[0]));
                strcpy(recall_buf[MAX_LINES - 1], (char *)rbuff);
            }
            return (int)(cs - rbuff);
        }
        if ((cs - rbuff) >= 2 && *(cs - 2) == CSI_KEY &&
            (c == UP_KEY || c == DN_KEY))
            cs = (unsigned char *)recall_line(c, (char *)rbuff);
    }

    fprintf(stderr, "Line too long : %s\n", rbuff);

    while ((c = getc(stream)) != '\n')
        if (c == EOF)
            return -1;

    return 0;
}


int
main(int argc, char *argv[])
{
    int n, status;
    pid_t pid;
    int opt = 0;
    char *p;
#ifdef CAN_PRETEND_LOGIN
    int islogin = 0;
#endif

#ifdef CAN_PRETEND_LOGIN
    if (!strcmp("login", basename(argv[0]))) {
        islogin++;
        login = 1;
    }
#endif

    infp = stdin;

    /* signal(SIGINT, SIG_IGN) removed — signal subsystem eliminated */

    if (tcgetpgrp(0) == 0)
        tcsetpgrp(0, getpid());

    super = geteuid() == 0;

    if (readlink(p = argv[0], tokenbuf, PATH_MAX) != -1)
        p = tokenbuf;
    if (strcmp(p + strlen(p) - 4, "resh") == 0)
        do_restrict = 1;
    if (*p == '-')
        login = do_restrict + 1;

#ifdef CAN_PRETEND_LOGIN
    if (!islogin) {
#endif
        while ((opt = getopt(argc, argv, "c:irv")) != -1) {
            switch (opt) {
            case 'c':
                optc = 1;
                interactive = -1;
                strcpy(cmdline, optarg);
                break;
            case 'i':
                interactive = 1;
                break;
            case 'r':
                do_restrict = 1;
                break;
            case 'v':
                verbose = 1;
                break;
            }
        }
#ifdef CAN_PRETEND_LOGIN
    } else {
        optind = argc;
    }
#endif

    if (optind < argc) {
        if (stack(argv[optind]) != 0)
            exit(1);
        fcntl(fileno(infp), F_SETFD, FD_CLOEXEC);
    } else if (!optc) {
        interactive = 1;
    }

    if (login && (opt = stack("/etc/esh")) == 0)
        do_restrict = 0;
    else if (login && opt == -1 && do_restrict) {
        sleep(1);
        exit(1);
    }

    if (getenv("PATH") == NULL) {
        strcpy(tokenbuf, "PATH=");
        confstr(_CS_PATH, tokenbuf + sizeof "PATH=" - 1,
            sizeof tokenbuf - sizeof "PATH=" - 1);
        putenv(strdup(tokenbuf));
    }

    if (getenv("SYSNAME") == NULL)
        putenv("SYSNAME=qrv");

    for (;;) {
        while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
            if (interactive == 1) {
                if (WIFSIGNALED(status))
                    printf("%d terminated with signal %d\n",
                        pid, WTERMSIG(status));
                else if (WIFEXITED(status))
                    printf("%d exited with status %d\n",
                        pid, WEXITSTATUS(status));
            }
        }

        if (optc) {
            optc = 0;
            goto doit;
        }

        if (interactive == 1 && isatty(fileno(infp))) {
            struct termios tios;

#ifndef ECHOKE
#define ECHOKE  0
#endif
#ifndef ONLCR
#define ONLCR   0
#endif
#ifndef ECHOCTL
#define ECHOCTL 0
#endif
            if (tcgetattr(fileno(infp), &tios) != -1) {
                tios.c_lflag |= ECHO | ECHOE | ECHOK | ECHOKE |
                    ECHONL | ICANON | IEXTEN | ISIG | ECHOCTL;
                tios.c_iflag |= ICRNL | BRKINT;
                tios.c_oflag |= OPOST | ONLCR;
                tios.c_cflag |= CREAD;
                tcsetattr(fileno(infp), TCSANOW, &tios);
            }
            printf(super ? "# " : "$ ");
            fflush(stdout);
        }

        if (interactive == -1)
            break;

        if ((n = fgetline((unsigned char *)cmdline,
                sizeof(cmdline), infp)) == -1) {
            if (stackindex) {
                fclose(infp);
                infp = stackfp[--stackindex];
                if (stackindex == 0) {
                    if (!interactive)
                        break;
                    if (login) {
                        do_restrict = login - 1;
                        login = 0;
                    }
                }
                continue;
            }
            break;
        }

        if (n == 0)
            continue;

        /* Strip leading white space */
        while (*cmdline == ' ' || *cmdline == '\t')
            strcpy(cmdline, cmdline + 1);

        if (*cmdline == '#')
            continue;

        aliascmd(cmdline, 0);

        if (verbose) {
            fprintf(stdout, "%s\n", cmdline);
            fflush(stdout);
        }

      doit:
        if ((status = tokenize(cmdline))) {
            fprintf(stderr, "%s\n", strerror(status));
            continue;
        }

        execing = 0;

        sigfillset(&inherit.sigdefault);
        inherit.flags = SPAWN_SETSIGDEF;

        if (back) {
            sigemptyset(&inherit.sigignore);
            sigaddset(&inherit.sigignore, SIGINT);
            sigaddset(&inherit.sigignore, SIGQUIT);
            inherit.flags |= SPAWN_SETSIGIGN;
        }

        if ((status = localcmd()) >= 0) {
            back = 1;
            if (status)
                fprintf(stderr, "%s: %s\n", tokenv[0], strerror(status));
        } else {
            int fd[3];

            fd[0] = iov[0] == -1 ? STDIN_FILENO : iov[0];
            fd[1] = iov[1] == -1 ? STDOUT_FILENO : iov[1];
            fd[2] = iov[2] == -1 ? STDERR_FILENO : iov[2];
            if (execing)
                inherit.flags |= SPAWN_EXEC;
            inherit.flags |= (unsigned long)debug;

            if (back && !piping && interactive == 1) {
                inherit.flags |= SPAWN_SETGROUP;
                inherit.pgroup = SPAWN_NEWPGROUP;
            }

            if (stackmax) {
                inherit.flags |= SPAWN_SETSTACKMAX;
                inherit.stack_max = (unsigned long)stackmax;
            }
            pid = spawnp(tokenv[0], 3, fd, &inherit, tokenv, environ);

            if ((back || debug) && interactive == 1) {
                if (pid == -1)
                    printf("Unable to start %s: %s\n",
                        tokenv[0], strerror(errno));
                else
                    printf("%d running %s\n", pid, tokenv[0]);
            }
        }

        for (n = 0; n < 3; ++n)
            if (iov[n] != -1)
                close(iov[n]);

        if (!back) {
            if (pid == -1) {
                fprintf(stderr, "%s\n", strerror(errno));
                laststat = EXIT_FAILURE;
                /* constant signals will abort "." scripts */
                if (errno == EINTR && stackindex) {
                    fclose(infp);
                    infp = stackfp[--stackindex];
                }
                continue;
            }

            waitpid(pid, &status, 0);

            if (WIFSIGNALED(status) && interactive == 1) {
                int sig = WTERMSIG(status);
                const char *name;
                switch (sig) {
                case SIGSEGV: name = "Memory fault"; break;
                case SIGBUS:  name = "Bus error"; break;
                case SIGILL:  name = "Illegal instruction"; break;
                case SIGFPE:  name = "Arithmetic exception"; break;
                case SIGABRT: name = "Aborted"; break;
                default:      name = "Terminated"; break;
                }
                printf("%s (signal %d)\n", name, sig);
            }

            status = WEXITSTATUS(status);
        }

        laststat = status;
    }

    return laststat;
}
