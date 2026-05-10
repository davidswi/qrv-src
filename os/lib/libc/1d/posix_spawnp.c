/*
 * SPDX-License-Identifier: QNX-QCL-2.0
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Adapted for QRV-OS, 2026.  Reformatted to QRV K&R + 4-space style.
 */

#include <unistd.h>     /* determines whether _POSIX_SPAWN is defined or not */
#ifdef _POSIX_SPAWN

#include <spawn.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <errno.h>
#include <limits.h>
#include <sys/stat.h>

extern char **environ;

static char *find_envvar(char *const envp[], const char *envvar);
static int parse_envvar_str(char *str, const char *token, char ***value);

/*
 * posix_spawnp — like posix_spawn(), except that <file> may be a
 * bare name; in that case the $PATH of the calling process is
 * searched for the executable, and posix_spawn() is then invoked
 * with the resolved absolute path.
 *
 * Errors:
 *   ENOENT  - <file> not found in any $PATH component (or $PATH unset).
 *   ENOMEM  - couldn't strdup($PATH) for tokenisation.
 *   any errno from posix_spawn() — see posix_spawn.c.
 */
int
posix_spawnp(pid_t *restrict pid, const char *restrict file,
             const posix_spawn_file_actions_t *file_actions,
             const posix_spawnattr_t *restrict attrp,
             char *const argv[restrict], char *const envp[restrict])
{
    if (file == NULL || *file == '\0')
        return EINVAL;
    if (*file == '/')
        return posix_spawn(pid, file, file_actions, attrp, argv, envp);

    int num_paths;
    int r = -1;
    int i;
    char *envvar_str;
    char **env_path;
    char path[PATH_MAX + 1];

    if ((envvar_str = find_envvar(environ, "PATH")) == NULL)
        return ENOENT;
    if ((envvar_str = strdup(envvar_str)) == NULL)
        return ENOMEM;

    if ((num_paths = parse_envvar_str(envvar_str, ":", &env_path)) <= 0) {
        free(envvar_str);
        return ENOENT;
    }

    for (i = 0; i < num_paths; i++) {
        struct stat dummy;

        if (strcmp(env_path[i], "./") == 0) {
            char *b;
            int trys = 5;

            while (--trys >= 0
                   && (b = getcwd(path, sizeof(path))) == NULL
                   && (r = errno) == EAGAIN)
                ;
            if (b == NULL) {
                if (r == EAGAIN)
                    break;          /* too many retries — give up */
                continue;           /* try next $PATH entry */
            }
            (void)strlcat(path, "/", sizeof(path));
            (void)strlcat(path, file, sizeof(path));
        } else {
            snprintf(path, sizeof(path) - 1, "%s/%s", env_path[i], file);
        }

        if (stat(path, &dummy) == 0) {
            r = posix_spawn(pid, path, file_actions, attrp, argv, envp);
            /*
             * POSIX: continue the search past EACCES, but stop on
             * any other error (or success).
             */
            if (r != EACCES)
                break;
        } else {
            r = errno;
        }
    }

    free(env_path);
    free(envvar_str);
    return r != -1 ? r : ENOENT;
}

/*
 * find_envvar — return a pointer to the value side of an env entry.
 *   find_envvar(environ, "PATH") on env={"PATH=./:/foo", ...} → "./:/foo"
 */
static char *
find_envvar(char *const envp[], const char *envvar)
{
    while (*envp != NULL) {
        char *s1 = *envp;
        size_t len = strlen(envvar);

        if (strncmp(s1, envvar, len) == 0 && s1[len] == '=')
            return s1 + len + 1;
        ++envp;
    }
    return NULL;
}

/*
 * parse_envvar_str — split <str> at <token> in place, returning the
 * count of tokens and a malloc'd array of pointers in *value.
 * Caller frees *value on a positive return.
 */
static int
parse_envvar_str(char *str, const char *token, char ***value)
{
    int n = 0;
    char *saveptr;
    char *s = strtok_r(str, token, &saveptr);

    *value = NULL;
    while (s != NULL) {
        char **tmp = realloc(*value, (size_t)(n + 1) * sizeof(*tmp));
        if (tmp == NULL) {
            free(*value);
            *value = NULL;
            return -1;
        }
        *value = tmp;
        (*value)[n++] = s;
        s = strtok_r(NULL, token, &saveptr);
    }
    return n;
}

#endif /* _POSIX_SPAWN */
