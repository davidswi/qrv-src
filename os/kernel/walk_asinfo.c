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

/**
 * \brief Walk asinfo entries in the syspage applying a given function.
 */
int walk_asinfo(const char *name, int (*func)(struct asinfo_entry *, char *, void *), void *data)
{
    char *str = SYSPAGE_ENTRY(strings)->data;
    struct asinfo_entry *as = SYSPAGE_ENTRY(asinfo);
    char *curr;
    unsigned num;

    num = _syspage_ptr->asinfo.entry_size / sizeof(*as);
    LOGF_D("walk_asinfo: name=%s num=%u str=%p as=%p\n",
           name ? name : "(null)", num, str, as);
    for (;;) {
        if (num == 0)
            return 1;
        curr = &str[as->name];
        LOGF_D("  as[%u]: start=%lx end=%lx name=%s\n",
               _syspage_ptr->asinfo.entry_size / sizeof(*as) - num,
               (unsigned long)as->start, (unsigned long)as->end, curr);
        if (name == NULL || strcmp(curr, name) == 0) {
            LOGF_D("  -> calling func %lx\n", (unsigned long)func);
            if (!func(as, curr, data))
                return 0;
        }
        ++as;
        --num;
    }
}

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(walk_asinfo);
#endif
