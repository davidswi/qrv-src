/*
 * vfslist — VFS type list management
 *
 * Based on FreeBSD vfslist.c, adapted for QRV-OS.
 * SPDX-License-Identifier: BSD-3-Clause
 */

#include <stdlib.h>
#include <string.h>

static int skipvfs;

int checkvfsname(const char *vfsname, const char **vfslist)
{
    if (vfslist == NULL)
        return 0;
    while (*vfslist != NULL) {
        if (strcmp(vfsname, *vfslist) == 0)
            return skipvfs;
        ++vfslist;
    }
    return !skipvfs;
}

const char **makevfslist(char *fslist)
{
    const char **av;
    int i;
    char *nextcp;

    if (fslist == NULL)
        return NULL;
    if (fslist[0] == 'n' && fslist[1] == 'o') {
        fslist += 2;
        skipvfs = 1;
    }
    for (i = 0, nextcp = fslist; *nextcp; nextcp++)
        if (*nextcp == ',')
            i++;
    av = malloc((size_t)(i + 2) * sizeof(char *));
    if (av == NULL)
        return NULL;
    nextcp = fslist;
    i = 0;
    av[i++] = nextcp;
    while ((nextcp = strchr(nextcp, ',')) != NULL) {
        *nextcp++ = '\0';
        av[i++] = nextcp;
    }
    av[i++] = NULL;
    return av;
}
