/*
 * mount — mount and report filesystems
 *
 * Based on QNX mount utility, adapted for QRV-OS.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 */

#include <sys/param.h>
#include <sys/mount.h>
#include <sys/wait.h>

#include <errno.h>
#include <fcntl.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/ftype.h>

#include "fstab.h"

int verbose;

int checkvfsname(const char *, const char **);
void catopt(char **, const char *);
int hasopt(const char *, const char *);
const char **makevfslist(char *);

static void mangle(char *, int *, const char ***, int *);
static int mountfs(const char *, const char *, const char *, unsigned,
                   const char *, const char *, int);
static void usage(void);
static int report_mounts(void);

#define _PATH_BIN     "/bin"
#define _PATH_USRBIN  "/usr/bin"
#define _PATH_SBIN    "/sbin"

#define BADTYPE(type) (strcmp(type, FSTAB_RW) && strcmp(type, FSTAB_RO))

/*
 * Parse generic mount option strings into flags.
 * Returns pointer to remaining (non-generic) options, or NULL.
 */
char *mount_parse_generic_args(char *options, unsigned *flags)
{
    char *opt, *saveptr, *result = NULL;
    char *buf = strdup(options);

    if (!buf)
        return NULL;

    for (opt = strtok_r(buf, ",", &saveptr); opt;
         opt = strtok_r(NULL, ",", &saveptr)) {
        if (!strcmp(opt, _MOPTION_RDONLY))
            *flags |= _MOUNT_READONLY;
        else if (!strcmp(opt, _MOPTION_RDWR))
            *flags &= ~_MOUNT_READONLY;
        else if (!strcmp(opt, _MOPTION_NOEXEC))
            *flags |= _MOUNT_NOEXEC;
        else if (!strcmp(opt, _MOPTION_EXEC))
            *flags &= ~_MOUNT_NOEXEC;
        else if (!strcmp(opt, _MOPTION_NOSUID))
            *flags |= _MOUNT_NOSUID;
        else if (!strcmp(opt, _MOPTION_SUID))
            *flags &= ~_MOUNT_NOSUID;
        else if (!strcmp(opt, _MOPTION_NOATIME))
            *flags |= _MOUNT_NOATIME;
        else if (!strcmp(opt, _MOPTION_ATIME))
            *flags &= ~_MOUNT_NOATIME;
        else if (!strcmp(opt, _MOPTION_REMOUNT))
            *flags |= _MOUNT_REMOUNT;
        else if (!strcmp(opt, _MOPTION_ENUMERATE))
            *flags |= _MOUNT_ENUMERATE;
        else if (!strcmp(opt, _MOPTION_BEFORE))
            *flags |= _MOUNT_BEFORE;
        else if (!strcmp(opt, _MOPTION_AFTER))
            *flags |= _MOUNT_AFTER;
        else if (!strcmp(opt, _MOPTION_OPAQUE))
            *flags |= _MOUNT_OPAQUE;
        else if (!strcmp(opt, _MOPTION_NOSTAT))
            *flags |= _MFLAG_OCB;
        else
            catopt(&result, opt);
    }

    free(buf);
    return result;
}

/*
 * Spawn a child process and wait for it to exit.
 * Returns the child's exit status, or -1 on error.
 */
static int spawn_wait(const char *path, char *const argv[])
{
    pid_t pid;
    int status;

    pid = spawnp(path, 0, NULL, NULL, argv, NULL);
    if (pid == -1)
        return -1;

    if (waitpid(pid, &status, 0) == -1)
        return -1;

    if (WIFEXITED(status))
        return WEXITSTATUS(status);

    return -1;
}

int main(int argc, char **argv)
{
    const char *mntfromname, *mntonname, *vfstype;
    const char **vfslist;
    char *options, *extoptions;
    struct fstab *fs;
    int all, rval, ch;
    unsigned init_flags;

    rval = 0;
    options = NULL;
    while (argc) {
        vfslist = NULL;
        mntfromname = mntonname = vfstype = extoptions = NULL;
        all = verbose = 0;
        init_flags = 0;
        while ((ch = getopt(argc, argv, "T:t:o:aurwv")) != -1) {
            switch (ch) {
            case 'a':
                all = 1;
                break;
            case 'u':
                init_flags |= _MOUNT_REMOUNT;
                break;
            case 'r':
                init_flags |= _MOUNT_READONLY;
                break;
            case 'w':
                init_flags &= ~_MOUNT_READONLY;
                break;
            case 'o':
                catopt(&options, optarg);
                break;
            case 'T':
                init_flags |= _MFLAG_OCB;
                vfslist = makevfslist(optarg);
                vfstype = optarg;
                break;
            case 't':
                init_flags &= ~_MFLAG_OCB;
                vfslist = makevfslist(optarg);
                vfstype = optarg;
                break;
            case 'v':
                verbose++;
                break;
            case '?':
            default:
                usage();
            }
        }
        argc -= optind;
        argv += optind;

        /* First non-option is the device name */
        if (argc > 0) {
            mntfromname = argv[0];
            argv++;
            argc--;
        }
        /* Next non-option is the mount point */
        if (argc > 0 && *argv[0] != '-') {
            mntonname = argv[0];
            argv++;
            argc--;
        }

        if (verbose) {
            fprintf(stderr, "mount: from [%s] on [%s] type [%s]\n",
                    mntfromname ? mntfromname : "NULL",
                    mntonname ? mntonname : "NULL",
                    vfstype ? vfstype : "NULL");
        }

        if (init_flags & _MOUNT_REMOUNT && !mntfromname) {
            fprintf(stderr, "mount: remount requires a mount point\n");
            exit(1);
        }

        /* No arguments: report mounts or mount from fstab */
        if (!mntfromname && !mntonname) {
            if (all || vfstype) {
                while ((fs = getfsent()) != NULL) {
                    if (BADTYPE(fs->fs_type) ||
                        checkvfsname(fs->fs_vfstype, vfslist) ||
                        hasopt(fs->fs_mntops, "noauto"))
                        continue;
                    if (vfstype && strcmp(vfstype, fs->fs_vfstype) != 0)
                        continue;
                    if (mountfs(fs->fs_vfstype, fs->fs_spec, fs->fs_file,
                                init_flags, options, fs->fs_mntops, 0)) {
                        exit(1);
                    }
                    rval++;
                }
                if (rval == 0) {
                    if (vfstype)
                        fprintf(stderr, "mount: no fstab entries for type %s\n",
                                vfstype);
                    else
                        fprintf(stderr, "mount: no fstab entries\n");
                    exit(1);
                }
            } else {
                report_mounts();
            }
            exit(0);
        }
        /* Device specified but no mount point */
        else if (mntfromname && !mntonname) {
            if (init_flags & _MOUNT_REMOUNT) {
                fs = NULL;
            } else {
                fs = getfsfile(mntfromname);
                if (!fs)
                    fs = getfsspec(mntfromname);
                if (fs && BADTYPE(fs->fs_type))
                    fs = NULL;
            }

            if (fs) {
                vfstype = fs->fs_vfstype;
                mntfromname = fs->fs_spec;
                mntonname = fs->fs_file;
                extoptions = fs->fs_mntops;
                init_flags = (init_flags & ~fs->init_mask) | fs->init_flags;
            } else if (init_flags & _MOUNT_REMOUNT) {
                mntonname = mntfromname;
                mntfromname = NULL;
            } else {
                mntonname = "/";
                init_flags |= _MOUNT_IMPLIED;
            }
        }

        if (!vfstype) {
            if (init_flags & (_MOUNT_ENUMERATE | _MOUNT_REMOUNT)) {
                vfstype = "";
            } else {
                /* Default to qrvfs */
                vfstype = "qrv";
            }
        }

        rval = mountfs(vfstype, mntfromname, mntonname,
                       init_flags, options, extoptions, 0);
        if (rval != 0)
            break;

        optind = 0;
    }

    exit(rval);
}

int hasopt(const char *mntopts, const char *option)
{
    int negative, found;
    char *opt, *optbuf;

    if (option[0] == 'n' && option[1] == 'o') {
        negative = 1;
        option += 2;
    } else {
        negative = 0;
    }
    optbuf = strdup(mntopts);
    found = 0;
    for (opt = optbuf; (opt = strtok(opt, ",")) != NULL; opt = NULL) {
        if (opt[0] == 'n' && opt[1] == 'o') {
            if (!strcasecmp(opt + 2, option))
                found = negative;
        } else if (!strcasecmp(opt, option)) {
            found = !negative;
        }
    }
    free(optbuf);
    return found;
}

/*
 * Attempt to mount a filesystem by spawning mount_<type> or fs-<type>.
 * Searches /bin, /usr/bin, /sbin and current directory.
 */
static int mountfs(const char *vfstype, const char *spec, const char *name,
                   unsigned flags, const char *options, const char *mntopts,
                   int skipmounted)
{
    static const char *edirs[] = {
        _PATH_SBIN, _PATH_BIN, _PATH_USRBIN, ".", NULL
    };
    const char **argv, **edir;
    /* Try both mount_<type> and fs-<type> naming conventions */
    char execname[MAXPATHLEN + 1];
    char mount_base[MAXPATHLEN], fs_base[MAXPATHLEN];
    int argc, i, maxargc;
    char *optbuf;

    (void)skipmounted;

    optbuf = NULL;
    if (mntopts)
        catopt(&optbuf, mntopts);
    if (options)
        catopt(&optbuf, options);
    if (!mntopts && !options)
        catopt(&optbuf, "rw");

    if (flags & _MOUNT_ENUMERATE)
        catopt(&optbuf, "enumerate");
    if (flags & _MOUNT_REMOUNT)
        catopt(&optbuf, "remount");
    if (flags & _MOUNT_IMPLIED)
        catopt(&optbuf, "implied");
    if (flags & _MOUNT_READONLY)
        catopt(&optbuf, "ro");
    if (flags & _MFLAG_OCB)
        catopt(&optbuf, "nostat");

    maxargc = 64;
    argv = malloc(sizeof(char *) * (size_t)maxargc);

    argc = 0;
    snprintf(mount_base, sizeof mount_base, "mount_%s", vfstype);
    snprintf(fs_base, sizeof fs_base, "fs-%s", vfstype);
    argv[argc++] = mount_base;  /* placeholder, updated per attempt */
    if (optbuf)
        mangle(optbuf, &argc, &argv, &maxargc);
    if (spec)
        argv[argc++] = spec;
    argv[argc++] = name;
    argv[argc] = NULL;

    if (verbose > 1) {
        fprintf(stderr, "mount: exec:");
        for (i = 0; i < argc; i++)
            fprintf(stderr, " %s", argv[i]);
        fprintf(stderr, "\n");
    }

    /* Try mount_<type> in each directory */
    edir = edirs;
    do {
        snprintf(execname, sizeof execname, "%s/%s", *edir, mount_base);
        argv[0] = mount_base;
        i = spawn_wait(execname, (char *const *)argv);
        if (i == 0) {
            free(argv);
            free(optbuf);
            return 0;
        }
        if (i != -1 || errno != ENOENT) {
            if (verbose)
                fprintf(stderr, "mount: %s: %s\n", execname, strerror(errno));
        }
    } while (*++edir != NULL);

    /* Try fs-<type> in each directory */
    edir = edirs;
    do {
        snprintf(execname, sizeof execname, "%s/%s", *edir, fs_base);
        argv[0] = fs_base;
        i = spawn_wait(execname, (char *const *)argv);
        if (i == 0) {
            free(argv);
            free(optbuf);
            return 0;
        }
        if (i != -1 || errno != ENOENT) {
            if (verbose)
                fprintf(stderr, "mount: %s: %s\n", execname, strerror(errno));
        }
    } while (*++edir != NULL);

    fprintf(stderr, "mount: can't %smount %s (type %s): %s\n",
            (flags & _MOUNT_REMOUNT) ? "re" : "",
            name ? name : "(null)",
            *vfstype ? vfstype : "default",
            strerror(errno));

    free(argv);
    free(optbuf);
    return 1;
}

void catopt(char **sp, const char *o)
{
    char *s;

    s = *sp;
    if (s) {
        size_t i = strlen(s);
        size_t j = i + 1 + strlen(o) + 1;
        s = realloc(s, j);
        snprintf(s + i, j - i, ",%s", o);
    } else {
        s = strdup(o);
    }
    *sp = s;
}

static void mangle(char *options, int *argcp, const char ***argvp,
                    int *maxargcp)
{
    char *p, *s;
    int argc = *argcp;
    const char **argv = *argvp;
    int maxargc = *maxargcp;

    for (s = options; (p = strsep(&s, ",")) != NULL;) {
        if (argc >= maxargc - 4) {
            maxargc <<= 1;
            argv = realloc(argv, (size_t)maxargc * sizeof(char *));
        }
        if (*p != '\0') {
            if (*p == '-') {
                argv[argc++] = p;
                p = strchr(p, '=');
                if (p) {
                    *p = '\0';
                    argv[argc++] = p + 1;
                }
            } else if (strcmp(p, "rw") != 0) {
                argv[argc++] = "-o";
                argv[argc++] = p;
            }
        }
    }

    *argcp = argc;
    *argvp = argv;
    *maxargcp = maxargc;
}

static void usage(void)
{
    fprintf(stderr,
        "usage: mount [-aruvw] [-t type | -T type] [-o options]"
        " [device] [mountpoint]\n"
        "       mount                       (list mounted filesystems)\n"
        "\n"
        "Options:\n"
        "  -a            mount every fstab entry (filter by -t if given)\n"
        "  -r            mount read-only\n"
        "  -w            mount read/write\n"
        "  -u            remount an already-mounted filesystem (update)\n"
        "  -v            verbose\n"
        "  -t type       send only to the server that owns 'device'\n"
        "  -T type       'device' is a hint for the server rather than a"
        " real device\n"
        "  -o options    comma-separated server-specific options\n");
    exit(1);
}

/*
 * Report mounted filesystems by walking /proc/mount.
 *
 * /proc/mount entries are named: nid,pid,chid,handle,ftype
 * We walk the tree and report directory-type entries.
 */
/*
 * Parse a /proc/mount entry name: "nd,pid,chid,handle,ftype"
 * Returns the number of fields parsed (5 on success).
 */
static int parse_mount_entry(const char *name, int *nd, int *pid,
                              int *chid, int *handle, int *ftype)
{
    int *fields[] = { nd, pid, chid, handle, ftype };
    const char *p = name;
    int i;

    for (i = 0; i < 5; i++) {
        char *end;
        long val = strtol(p, &end, 10);
        if (end == p)
            return i;
        *fields[i] = (int)val;
        if (i < 4) {
            if (*end != ',')
                return i + 1;
            p = end + 1;
        }
    }
    return 5;
}

static int walk_mounts(char *path, int pathsize, int offset)
{
    DIR *dp;
    struct dirent *dent;
    struct stat st;
    int nd, pid, chid, handle, ftype;
    int len, ret;

    dp = opendir(path);
    if (!dp)
        return 0;

    len = (int)strlen(path);

    while ((dent = readdir(dp)) != NULL) {
        if (strcmp(dent->d_name, ".") == 0 || strcmp(dent->d_name, "..") == 0)
            continue;

        if (len + (int)strlen(dent->d_name) + 1 >= pathsize)
            continue;

        path[len] = '/';
        strcpy(&path[len + 1], dent->d_name);

        if (stat(path, &st) == -1)
            continue;

        ret = parse_mount_entry(dent->d_name, &nd, &pid, &chid,
                                &handle, &ftype);

        /* Recurse into non-mount directories */
        if (ret != 5) {
            if (S_ISDIR(st.st_mode))
                walk_mounts(path, pathsize, offset);
            continue;
        }

        /* Skip mount placeholders */
        if (ftype == _FTYPE_MOUNT)
            continue;

        /* Report real filesystem entries */
        if (S_ISDIR(st.st_mode) && ftype == _FTYPE_ANY) {
            path[len] = '\0';
            printf("pid %d on %s\n", pid,
                   *(path + offset) == '\0' ? "/" : path + offset);
        }
    }

    path[len] = '\0';
    closedir(dp);
    return 0;
}

static int report_mounts(void)
{
    char buffer[PATH_MAX];

    strcpy(buffer, "/proc/mount");
    walk_mounts(buffer, PATH_MAX, (int)strlen(buffer));
    return 0;
}
