/*
 * __getset_thread_name — get/set thread name via kernel or devctl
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

#include <stdio.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <malloc.h>
#include <pthread.h>
#include <sys/qrv_core.h>
#include <sys/procfs.h>

int
__getset_thread_name(pid_t pid, pthread_t tid,
                     const char *newname, int newname_len, char *prevname, int prevname_len)
{
    int ret, islocal, fd;
    struct _thread_name *tn;
    procfs_threadctl tctl;

    islocal = (pid == 0 || pid == getpid()) && (tid == 0 || tid == pthread_self());

    if (newname_len < 0)
        newname_len = -1;
    if (prevname_len < 0)
        prevname_len = 0;
    if (newname_len > QRV_FLG_THREAD_NAME_MAX)
        return E2BIG;
    if (!islocal && tid == 0)
        return EINVAL;
    if (pid == 0)
        pid = getpid();

    /* Local thread access — use kernel call directly */
    if (islocal) {
        int onstack = 1;
        size_t namelen;

        namelen = (size_t) ((newname_len > prevname_len) ? newname_len : prevname_len);

        if (sizeof(tctl.data) > (sizeof(*tn) + namelen)) {
            tn = (struct _thread_name *) &tctl.data;
        } else if ((tn = alloca(sizeof(*tn) + namelen)) == NULL) {
            onstack = 0;
            tn = malloc(sizeof(*tn) + namelen);
            if (tn == NULL)
                return errno;
        }

        tn->name_buf_len = (int) namelen;
        tn->new_name_len = newname_len;
        if (newname_len > 0)
            memcpy(tn->name_buf, newname, (size_t) newname_len);

        ret = ThreadCtl_r(QRV_TCTL_NAME, tn);
        if (ret == EOK && prevname_len > 0) {
            strncpy(prevname, tn->name_buf, (size_t) (prevname_len - 1));
            prevname[prevname_len - 1] = '\0';
        }

        if (!onstack)
            free(tn);

        return ret;
    }

    /* Non-local thread/process access — use devctl */
    snprintf(tctl.data, sizeof(tctl.data), "/proc/%d/as", pid);
    fd = open(tctl.data, (newname_len >= 0) ? O_RDWR : O_RDONLY);
    if (fd == -1)
        return errno;
    memset(&tctl, 0, sizeof(tctl));

    tctl.tid = (_Uint32t) tid;
    tctl.cmd = QRV_TCTL_NAME;

    tn = (struct _thread_name *) (&tctl.data);
    tn->name_buf_len = sizeof(tctl.data) - sizeof(*tn);

    if (newname_len > (int) tn->name_buf_len || prevname_len > (int) tn->name_buf_len) {
        close(fd);
        return E2BIG;
    }

    tn->new_name_len = newname_len;
    if (newname_len > 0)
        memcpy(tn->name_buf, newname, (size_t) newname_len);

    ret = devctl(fd, DCMD_PROC_THREADCTL, &tctl, sizeof(tctl), NULL);

    if (ret == EOK && prevname_len > 0) {
        strncpy(prevname, tn->name_buf, (size_t) (prevname_len - 1));
        prevname[prevname_len - 1] = '\0';
    }

    close(fd);
    return ret;
}
