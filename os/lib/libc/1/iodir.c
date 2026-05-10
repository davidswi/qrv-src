/*
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 * Licensed under QNX QCL 2.0. Adapted for QRV-OS.
 *
 * opendir/readdir/closedir — directory I/O via message-passing.
 */

#include <share.h>
#include <stddef.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <malloc.h>
#include <string.h>
#include <stdlib.h>
#include <dirent.h>
#include <pthread.h>
#include <sys/iomsg.h>
#include <devctl/dcmd_all.h>

#include "connect.h"

#define BUF_SIZE    4096

#define D_DEFAULT_FLAGS (D_FLAG_FILTER)

struct _fd_block {
    int     count, index;
    int     *fds;
};

#define DATA_COUNT  50
typedef struct _cursor {
    struct _cursor *next;
    unsigned        count;
    char           *data[DATA_COUNT];
} cursor_t;

struct _dir {
    struct _fd_block    dd_fd_block;
    struct _cursor     *dd_cursor;
    unsigned            dd_flags;
    int                 dd_pos;
    int                 dd_loc;
    int                 dd_size;
    char               *dd_buf;
    char               *dd_path;
};

static int
compare(const void *p1, const void *p2)
{
    const char *p1c = (const char *)p1;
    const char **p2c = (const char **)p2;
    return strcmp(p1c, *p2c);
}

static int
find_with_insert(cursor_t **chead, char *name)
{
    cursor_t *ctarget;
    unsigned indx;

    if (!(ctarget = *chead)) {
        ctarget = calloc(sizeof(cursor_t), 1);
        if (!(*chead = ctarget)) {
            errno = ENOMEM;
            return 0;
        }
        ctarget->data[0] = strdup(name);
        if (ctarget->data[0] == NULL) {
            free(ctarget);
            errno = ENOMEM;
            return 0;
        }
        ctarget->count++;
        return 0;
    }

    do {
        if (bsearch(name, ctarget->data, ctarget->count,
                sizeof(char *), compare))
            return 1;
    } while (ctarget->next && (ctarget = ctarget->next));

    if (ctarget->count >= DATA_COUNT)
        return find_with_insert(&ctarget->next, name);

    for (indx = 0; indx < ctarget->count; indx++) {
        if (strcmp(name, ctarget->data[indx]) < 0)
            break;
    }
    memmove(&ctarget->data[indx + 1], &ctarget->data[indx],
        (ctarget->count - indx) * sizeof(char *));
    ctarget->data[indx] = strdup(name);
    if (ctarget->data[indx] == NULL) {
        errno = ENOMEM;
        return 0;
    }
    ctarget->count++;
    return 0;
}

static void
free_cursor(cursor_t **chead)
{
    cursor_t *cursor;
    unsigned i;

    for (cursor = *chead; cursor; cursor = *chead) {
        *chead = cursor->next;
        for (i = 0; i < cursor->count; i++)
            free(cursor->data[i]);
        free(cursor);
    }
}


DIR *
opendir(const char *path)
{
    DIR *dirp;
    struct fcntl_stat {
        struct {
            struct _io_devctl   i;
            int                 flags;
        } devctl;
        struct _io_stat stat;
    } msg;
    struct stat buff;

    if (!(dirp = malloc(sizeof *dirp + 8 + BUF_SIZE))) {
        errno = ENOMEM;
        return 0;
    }
    memset(dirp, 0, sizeof(*dirp) + BUF_SIZE);
    dirp->dd_flags = D_DEFAULT_FLAGS;
    dirp->dd_buf = (char *)(((uintptr_t)(dirp + 1) + 7) & ~(uintptr_t)7);

    dirp->dd_fd_block.fds = NULL;
    dirp->dd_fd_block.index = 0;
    dirp->dd_fd_block.count = 0;

    msg.devctl.i.type = _IO_DEVCTL;
    msg.devctl.i.combine_len =
        offsetof(struct fcntl_stat, stat) | _IO_COMBINE_FLAG;
    msg.devctl.i.dcmd = DCMD_ALL_SETFLAGS;
    msg.devctl.i.nbytes = sizeof msg.devctl.flags;
    msg.devctl.i.zero = 0;
    msg.devctl.flags = O_CLOEXEC | O_NOCTTY;
    msg.stat.type = _IO_STAT;
    msg.stat.combine_len = sizeof msg.stat;
    msg.stat.zero = 0;

    if (_connect_fd(0, path, 0,
            O_RDONLY | O_NONBLOCK | O_CLOEXEC | O_NOCTTY,
            SH_DENYNO, _IO_CONNECT_COMBINE, 1,
            _IO_FLAG_RD, 0, 0, sizeof msg, &msg, sizeof buff, &buff, 0,
            &dirp->dd_fd_block.count,
            &dirp->dd_fd_block.fds) == -1) {
        goto bad_alloc;
    }

    if (!S_ISDIR(buff.st_mode)) {
        dirp->dd_fd_block.count--;
        while (dirp->dd_fd_block.fds &&
               dirp->dd_fd_block.count >= 0) {
            close(dirp->dd_fd_block.fds[dirp->dd_fd_block.count--]);
        }
        errno = ENOTDIR;
        goto bad_alloc;
    }

    dirp->dd_size = dirp->dd_loc = 0;
    dirp->dd_fd_block.index = 0;

    if (dirp->dd_fd_block.count <= 1)
        dirp->dd_flags &= ~(unsigned)D_FLAG_FILTER;

    return dirp;

bad_alloc:
    if (dirp) {
        if (dirp->dd_fd_block.fds)
            free(dirp->dd_fd_block.fds);
        free(dirp);
    }
    return 0;
}

struct dirent64 *
readdir64(DIR *dirp)
{
    struct dirent64 *d;
    unsigned xtype;

    xtype = (dirp->dd_flags & D_FLAG_STAT) ? _IO_XFLAG_DIR_EXTRA_HINT : 0;
    do {
        if (dirp->dd_loc >= dirp->dd_size) {
            dirp->dd_loc = 0;

            do {
                if ((dirp->dd_fd_block.index >=
                     dirp->dd_fd_block.count) ||
                    (dirp->dd_size = (int)_readx(
                        dirp->dd_fd_block.fds[dirp->dd_fd_block.index],
                        dirp->dd_buf, BUF_SIZE, xtype, "", 0)) == -1) {
                    dirp->dd_size = 0;
                    return NULL;
                }

                if (dirp->dd_size > BUF_SIZE)
                    dirp->dd_size = 0;

                if (dirp->dd_size == 0) {
                    if (++dirp->dd_fd_block.index >=
                        dirp->dd_fd_block.count)
                        return 0;
                }
            } while (dirp->dd_size == 0);
        }

        d = (struct dirent64 *)&dirp->dd_buf[dirp->dd_loc];
        dirp->dd_loc += d->d_reclen;
    } while ((dirp->dd_flags & D_FLAG_FILTER) &&
             find_with_insert(&dirp->dd_cursor, d->d_name));

    dirp->dd_pos++;
    return d;
}

/* readdir() is aliased to readdir64() via __ALIAS64 in <dirent.h> */

int
closedir(DIR *dirp)
{
    int ret = 0;

    while (--dirp->dd_fd_block.count >= 0)
        ret |= close(dirp->dd_fd_block.fds[dirp->dd_fd_block.count]);

    if (dirp->dd_fd_block.fds)
        free(dirp->dd_fd_block.fds);
    if (dirp->dd_cursor)
        free_cursor(&dirp->dd_cursor);
    free(dirp);
    return ret;
}

void
rewinddir(DIR *dirp)
{
    int i;

    for (i = 0; i < dirp->dd_fd_block.count; i++)
        lseek(dirp->dd_fd_block.fds[i], 0, SEEK_SET);
    dirp->dd_fd_block.index = 0;

    if (dirp->dd_cursor)
        free_cursor(&dirp->dd_cursor);

    dirp->dd_loc = 0;
    dirp->dd_pos = 0;
    dirp->dd_size = 0;
}
