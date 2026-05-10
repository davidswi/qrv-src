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


struct kerargs_limits_get {
    uid_t uid;
    tLimits *limits;
};

void kerext_limits_get(void *data)
{
    struct kerargs_limits_get *kap = data;
    tThread *act = get_active_thread(get_cpunum());
    tLimits *lip;

    if ((lip = lookup_limits(kap->uid)) == NULL) {
        kererr(act, ESRCH);
        return;
    }

    *kap->limits = *lip;
    lock_kernel();
    SETKSTATUS(act, 0);
}

int LimitsGet(uid_t uid, tLimits * limits)
{
    struct kerargs_limits_get data;

    data.uid = uid;
    data.limits = limits;
    return (__Ring0(kerext_limits_get, &data));
}


struct kerargs_limits_set {
    uid_t uid;
    unsigned **maxes;
};

void kerext_limits_set(void *data)
{
    struct kerargs_limits_set *kap = data;
    tThread *act = get_active_thread(get_cpunum());
    tLimits *lip;

    if ((lip = lookup_limits(kap->uid)) == NULL) {
        lock_kernel();
        if ((lip = object_alloc(NULL, &limits_souls)) == NULL) {
            kererr(act, ESRCH);
            return;
        }

        lip->next = limits_list;
        limits_list = lip;
    }

    memcpy(lip->max, kap->maxes, sizeof(lip->max));

    lock_kernel();
    SETKSTATUS(act, 0);
}

int LimitsSet(uid_t uid, unsigned **maxes)
{
    struct kerargs_limits_set data;

    data.uid = uid;
    data.maxes = maxes;
    return (__Ring0(kerext_limits_set, &data));
}
