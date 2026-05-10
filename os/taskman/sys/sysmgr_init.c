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

#include "externs.h"
#include <gulliver.h>
#include <sys/conf.h>
#include <sys/sysmgr.h>

/* QRV is little-endian only */
#define	ENDIAN	""

int sysmgr_confstr_set(int cmd, int name, const char *str)
{
    size_t len = strlen(str);

    if (strchr(str, ' ')) {
        char *p1, *s = 0;
        const char *p2;

        p1 = alloca(len + 1);
        if (p1 == NULL) {
            return ENOMEM;
        }

        for (s = p1, p2 = str; (*p1 = *p2); p1++, p2++) {
            if (*p1 == ' ') {
                *p1 = '_';
            }
        }
        str = (const char *) s;
    }
    return sysmgr_conf_set(SYSMGR_PID, _CONF_STR | (unsigned)cmd,
                           name & ~(int)_CS_SET, (long)strlen(str), str);
}

// This is here to make internal calls to sysconf() not send a
// message to the process manager.
static const long sysmgr_internal_table[] = {
    _CONF_VALUE_NUM | _CONF_INDIRECT | _SC_PAGESIZE, (intptr_t) & memmgr.pagesize,
    _CONF_END
};


void sysmgr_init(void)
{
    _sysconf_list = (long *) &sysmgr_internal_table;

    // "os_version_string" defined in automatically created timestamp.c
    // file, value determined by the QRV_VERSION macro in <sys/qrv_core.h>
    sysmgr_confstr_set(0, _CS_RELEASE, os_version_string);

    // "timestamp" defined in automatically created timestamp.c file,
    // value determined by time of procnto link.
    sysmgr_confstr_set(0, _CS_VERSION, timestamp);

    sysmgr_confstr_set(0, _CS_ARCHITECTURE, CPU_STRINGNAME ENDIAN);
}
