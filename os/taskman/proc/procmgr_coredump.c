/*
 * QRV Operating System: adaptation of QNX 6.4.1 for 64-bit RISC-V and x86_64.
 *
 * Original copyright:
 *     (c) 2008 QNX Software Systems Ltd. All rights reserved.
 *     SPDX-License-Identifier: QNX-QCL-2.0
 *
 * Modifications copyright:
 *     (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *     SPDX-License-Identifier: Apache-2.0
 *
 * See the Licenses/ directory at the project top for license texts.
 */

#include <fcntl.h>
#include <share.h>
#include "externs.h"
#include "procmgr_internal.h"

int procmgr_coredump(message_context_t * ctp, int code, unsigned flags, void *handle)
{
    union sigval value = ctp->msg->pulse.value;
    int dumped = 0;
    int fd;
    tProcess *prp;

    if (procmgr_scoid != ctp->msg->pulse.scoid) {
        return 0;
    }

    if (proc_thread_pool_reserve() == 0) {
        /*
         * Try to cause dumper to write a core file
         */
        if ((fd = _connect(0, "/proc/dumper", 0, O_WRONLY, SH_DENYNO, _IO_CONNECT_OPEN,
                           0, _IO_FLAG_RD | _IO_FLAG_WR, _FTYPE_DUMPER, 0, 0, 0, 0, 0, 0)) != -1) {
            char buff[2 * (INT_STRLEN_MAXIMUM(int) + 1)];
            char *p;

            ultoa((unsigned long)value.sival_int, buff, 10);
            p = &buff[strlen(buff)];
            if ((prp = proc_lock_pid(value.sival_int))) {
                if (prp->rlimit_vals_soft[RLIMIT_CORE] != RLIM_INFINITY) {
                    // set a maximum core size.
                    *p++ = ' ';
                    ultoa(prp->rlimit_vals_soft[RLIMIT_CORE], p, 10);
                    p += strlen(p);
                }
                proc_unlock(prp);
            }
            if (write(fd, buff, (size_t)(p - buff)) != -1) {
                /*
                 * A Dump file are written....
                 */
                dumped = 1;
            }
            close(fd);
        }

        proc_thread_pool_reserve_done();
    }

    /*
     * Only leave the QRV_FLG_PROC_COREDUMP flag on if a dump file was
     * really created. The termer thread looks at this flag to report
     * if a coredump file was created.
     */
    if (!dumped) {
        if ((prp = proc_lock_pid(value.sival_int))) {
            prp->flags &= ~QRV_FLG_PROC_COREDUMP;
            proc_unlock(prp);
        }
    }

    /*
     * Let the process terminate normally...
     */
    (void) ProcessDestroyAll(value.sival_int);

    return 0;
}
