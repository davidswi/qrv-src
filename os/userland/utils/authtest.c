/*
 * authtest — smoke-test the libc password-auth chain.
 *
 *   authtest <username>
 *
 * Reads /etc/passwd via getpwnam(), reads /etc/shadow via getspnam()
 * if the passwd entry has a "x" placeholder, prompts for the password
 * via getpass(), runs crypt(input, stored_hash), and reports whether
 * they match.  This is what login(8) will do internally; running it
 * standalone lets us verify the libc plumbing without bringing up
 * getty + login first.
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <crypt.h>
#include <pwd.h>
#include <shadow.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

int
main(int argc, char *argv[])
{
    struct passwd *pw;
    const char    *stored;
    char          *attempt;
    char          *guess;

    if (argc != 2) {
        fprintf(stderr, "usage: authtest <username>\n");
        return 2;
    }

    pw = getpwnam(argv[1]);
    if (!pw) {
        fprintf(stderr, "authtest: %s: not in /etc/passwd\n", argv[1]);
        return 1;
    }
    printf("user:    %s\n", pw->pw_name);
    printf("uid/gid: %u/%u\n", (unsigned)pw->pw_uid, (unsigned)pw->pw_gid);
    printf("home:    %s\n", pw->pw_dir);
    printf("shell:   %s\n", pw->pw_shell);

    /* Determine where the hash actually lives. */
    if (pw->pw_passwd && pw->pw_passwd[0] == 'x' && pw->pw_passwd[1] == '\0') {
        struct spwd *sp = getspnam(pw->pw_name);
        if (!sp) {
            fprintf(stderr, "authtest: %s: shadow entry missing\n", argv[1]);
            return 1;
        }
        stored = sp->sp_pwdp;
    } else {
        stored = pw->pw_passwd;
    }

    if (!stored || !*stored) {
        printf("(empty password slot — accepting any input)\n");
        return 0;
    }

    guess = getpass("Password: ");
    if (!guess) {
        fprintf(stderr, "authtest: getpass failed\n");
        return 1;
    }

    attempt = crypt(guess, stored);
    /* Wipe the cleartext as soon as we're done with it. */
    memset(guess, 0, strlen(guess));

    if (!attempt) {
        fprintf(stderr, "authtest: crypt failed\n");
        return 1;
    }

    if (strcmp(attempt, stored) == 0) {
        puts("OK — password matches.");
        return 0;
    }
    puts("FAIL — password does not match.");
    return 1;
}
