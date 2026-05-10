/*
 * QRV login: authenticate a user against /etc/passwd + /etc/shadow,
 * then spawn the user's shell.
 *
 * Usage: login [name]
 *   With a name on the command line (the typical way getty calls
 *   us), we skip the "login:" prompt and only ask for the password.
 *   Without it, we prompt for both.
 *
 * Auth chain: getpwnam → getspnam (when /etc/passwd has "x") →
 *             getpass → crypt(input, stored_hash) → strcmp.
 *
 * On success we setgid + setuid + chdir(home) + posix_spawn(shell)
 * with argv[0] = "-shellname" so mksh treats it as a login shell
 * (sources /etc/profile, ~/.profile).
 *
 * No utmp/wtmp yet — that's Phase G, gated on a writable filesystem.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <sys/types.h>
#include <sys/wait.h>
#include <crypt.h>
#include <errno.h>
#include <pwd.h>
#include <shadow.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define MAX_TRIES        3
#define BACKOFF_SECONDS  3
#define DEFAULT_PATH     "/bin:/sbin:/usr/bin:/usr/sbin"
#define DEFAULT_SHELL    "/bin/mksh"
#define NAME_MAX_LEN     32
#define PASS_MAX_LEN     128

extern char **environ;

static void
prompt_name(char *buf, size_t bufsz)
{
    fputs("login: ", stdout);
    fflush(stdout);
    if (!fgets(buf, (int)bufsz, stdin))
        exit(0);
    size_t n = strlen(buf);
    while (n && (buf[n - 1] == '\n' || buf[n - 1] == '\r'))
        buf[--n] = '\0';
}

/*
 * Look up the stored password hash.  /etc/passwd's pw_passwd may be:
 *   - "x"  → the real hash lives in /etc/shadow under the same name
 *   - ""   → no password required (open account)
 *   - hash → the hash is right there (legacy)
 *
 * Returns NULL if the user has no shadow entry but pw_passwd is "x"
 * (which we treat as a hard fail — never let an "x" account through).
 */
static const char *
stored_hash(const struct passwd *pw)
{
    if (!pw->pw_passwd)
        return NULL;
    if (pw->pw_passwd[0] == 'x' && pw->pw_passwd[1] == '\0') {
        struct spwd *sp = getspnam(pw->pw_name);
        return sp ? sp->sp_pwdp : NULL;
    }
    return pw->pw_passwd;
}

/*
 * Compute "-basename(shell)" so the spawned shell sees argv[0]
 * starting with '-' and treats itself as a login shell.
 */
static char *
make_login_argv0(const char *shell)
{
    const char *base = strrchr(shell, '/');
    char       *out;

    base = base ? base + 1 : shell;
    out  = malloc(strlen(base) + 2);
    if (!out)
        return NULL;
    out[0] = '-';
    strcpy(out + 1, base);
    return out;
}

int
main(int argc, char *argv[])
{
    char           name[NAME_MAX_LEN + 1] = "";
    char          *guess;
    struct passwd *pw    = NULL;
    const char    *hash  = NULL;
    int            tries = 0;

    /* Ignore terminal signals so a stray ^C doesn't drop the
     * caller-visible "Login incorrect" path mid-prompt. */
    signal(SIGINT,  SIG_IGN);
    signal(SIGQUIT, SIG_IGN);

    if (argc > 1) {
        strncpy(name, argv[1], sizeof(name) - 1);
        name[sizeof(name) - 1] = '\0';
    }

    for (;;) {
        if (!*name)
            prompt_name(name, sizeof(name));

        pw   = getpwnam(name);
        hash = pw ? stored_hash(pw) : NULL;

        /* Empty hash + valid pw → no password required.  Don't
         * even prompt. */
        if (pw && hash && !*hash)
            goto ok;

        /* Always prompt for a password, even when the user doesn't
         * exist or has no shadow entry — keeps timing roughly
         * uniform between bad-name and bad-password failures. */
        guess = getpass("Password: ");
        if (!guess) {
            fputs("\nlogin: getpass failed\n", stderr);
            return 1;
        }

        if (pw && hash && *hash) {
            char *enc = crypt(guess, hash);
            if (enc && strcmp(enc, hash) == 0) {
                memset(guess, 0, strlen(guess));
                goto ok;
            }
        }
        memset(guess, 0, strlen(guess));

        if (++tries >= MAX_TRIES) {
            fputs("Maximum number of tries exceeded.\n", stderr);
            return 1;
        }
        fputs("Login incorrect\n", stdout);
        sleep(BACKOFF_SECONDS);
        /* Re-prompt for the name on retry. */
        name[0] = '\0';
    }

ok:
    /* Pop the user into their home directory; / on failure (no home).
     * `home_ok` records whether chdir succeeded so the PWD env var
     * below stays consistent with the actual cwd. */
    int home_ok = (chdir(pw->pw_dir) == 0);
    if (!home_ok)
        chdir("/");

    /* Drop privileges.  setgid before setuid — once setuid'd we may
     * not be able to setgid anymore.  No supplementary groups yet
     * (no getgrouplist either). */
    if (setgid(pw->pw_gid) < 0) {
        perror("setgid");
        return 1;
    }
    if (setuid(pw->pw_uid) < 0) {
        perror("setuid");
        return 1;
    }

    /* Establish a clean environment for the new session.
     * PWD intentionally carries pw_dir (the symlink-style path) rather
     * than the canonicalized cwd, so the shell prompt reads
     * "/home/qrvuser" and not "/usr/home/qrvuser" when /home is a
     * symlink to /usr/home.  POSIX-compliant shells (mksh included)
     * keep PWD as-given so long as it resolves to the same directory
     * as getcwd(). */
    setenv("HOME",    pw->pw_dir,  1);
    setenv("PWD",     home_ok ? pw->pw_dir : "/", 1);
    setenv("USER",    pw->pw_name, 1);
    setenv("LOGNAME", pw->pw_name, 1);
    setenv("SHELL",   pw->pw_shell[0] ? pw->pw_shell : DEFAULT_SHELL, 1);
    setenv("PATH",    DEFAULT_PATH, 0);   /* don't clobber if already set */

    const char *shell = pw->pw_shell[0] ? pw->pw_shell : DEFAULT_SHELL;
    char *argv0 = make_login_argv0(shell);
    if (!argv0)
        return 1;
    char *spawn_argv[2] = { argv0, NULL };

    pid_t pid;
    int   status;
    if (posix_spawn(&pid, shell, NULL, NULL, spawn_argv, environ) != 0) {
        perror(shell);
        free(argv0);
        return 1;
    }
    free(argv0);

    if (waitpid(pid, &status, 0) < 0) {
        perror("waitpid");
        return 1;
    }
    return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}
