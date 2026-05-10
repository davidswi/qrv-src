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

struct kerargs_cred_dirty {
    pid_t pid;
};

static void kerext_cred_dirty(void *data)
{
    struct kerargs_cred_dirty *kap = data;
    tProcess *prp;

    if ((prp = lookup_pid(kap->pid)) == NULL) {
        kererr(get_active_thread(get_cpunum()), ESRCH);
        return;
    }
    lock_kernel();
    cred_dirty(prp);
    SETKSTATUS(get_active_thread(get_cpunum()), 0);
}

int CredDirty(pid_t pid)
{
    struct kerargs_cred_dirty data;

    data.pid = pid;
    return (int)__Ring0(kerext_cred_dirty, &data);
}


struct kerargs_cred_get {
    pid_t pid;
    struct _cred_info *cip;
};

static void kerext_cred_get(void *data)
{
    struct kerargs_cred_get *kap = data;
    tProcess *prp;

    if ((prp = lookup_pid(kap->pid)) == NULL) {
        kererr(get_active_thread(get_cpunum()), ESRCH);
        return;
    }
    *kap->cip = prp->cred->info;

    lock_kernel();
    SETKSTATUS(get_active_thread(get_cpunum()), 0);
}

int CredGet(pid_t pid, struct _cred_info *cip)
{
    struct kerargs_cred_get data;

    data.pid = pid;
    data.cip = cip;
    return (int)__Ring0(kerext_cred_get, &data);
}


struct kerargs_cred_set {
    pid_t pid;
    struct _cred_info *cip;
};


static void kerext_cred_set(void *data)
{
    struct kerargs_cred_set *kap = data;
    int status;
    tProcess *prp;

    if ((prp = lookup_pid(kap->pid)) == NULL) {
        kererr(get_active_thread(get_cpunum()), ESRCH);
        return;
    }

    lock_kernel();
    cred_dirty(prp);

    //Don't do the cred_set in SETKSTATUS, may use parm twice
    status = cred_set(&prp->cred, kap->cip);
    SETKSTATUS(get_active_thread(get_cpunum()), status);
}

int CredSet(pid_t pid, struct _cred_info *cip)
{
    struct kerargs_cred_set data;

    data.pid = pid;
    data.cip = cip;
    return (int)__Ring0(kerext_cred_set, &data);
}

#include "ksymtab.h"
EXPORT_SYMBOL(CredGet);
EXPORT_SYMBOL(CredSet);
