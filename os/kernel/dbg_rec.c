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

// This file is only used for kernel debugging purposes


#define RSIZE 0x100
int rbuff[RSIZE];
unsigned ridx;
#define ADV(r,i)	(((r) + (i)) & (RSIZE-1))

static
#if defined(__GNUC__)
 inline
#endif
unsigned get_ridx(unsigned inc)
{
    unsigned result;

#if CONFIG_PROCESSORS_MAX > 1
    unsigned new;

    do {
        result = ridx;
        new = ADV(result, inc);
    } while (_smp_cmpxchg(&ridx, result, new) != result);
#else
    unsigned prev;

    prev = InterruptStatus();
    InterruptDisable();
    result = ridx;
    ridx = ADV(result, inc);
    if (prev) {
        InterruptEnable();
    }
#endif
    return result;
}

void rec(int num)
{
    rbuff[get_ridx(1)] = num;
}

void rec_who(int num)
{
    unsigned my_cpu;
    unsigned i;
    tProcess *prp;

    my_cpu = get_cpunum();
    prp = get_active_thread(my_cpu)->aspace_prp;
    if (prp == NULL)
        prp = get_active_thread(my_cpu)->process;
    i = get_ridx(2);
    rbuff[i] = num;
    i = ADV(i, 1);
    rbuff[i] = (my_cpu << 28) + ((prp->pid & 0xffff) << 4) + get_active_thread(my_cpu)->tid;
}

void rec_who2(int num, int num2)
{
    unsigned my_cpu;
    tProcess *prp;
    unsigned i;

    my_cpu = get_cpunum();
    prp = get_active_thread(my_cpu)->aspace_prp;
    if (prp == NULL)
        prp = get_active_thread(my_cpu)->process;
    i = get_ridx(3);
    rbuff[i] = num;
    i = ADV(i, 1);
    rbuff[i] = num2;
    i = ADV(i, 1);
    rbuff[i] = (my_cpu << 28) + ((prp->pid & 0xffff) << 4) + get_active_thread(my_cpu)->tid;
}

void rec_who3(int num, int num2, int num3)
{
    unsigned my_cpu;
    tProcess *prp;
    unsigned i;

    my_cpu = get_cpunum();
    prp = get_active_thread(my_cpu)->aspace_prp;
    if (prp == NULL)
        prp = get_active_thread(my_cpu)->process;
    i = get_ridx(4);
    rbuff[i] = num;
    i = ADV(i, 1);
    rbuff[i] = num2;
    i = ADV(i, 1);
    rbuff[i] = num3;
    i = ADV(i, 1);
    rbuff[i] = (my_cpu << 28) + ((prp->pid & 0xffff) << 4) + get_active_thread(my_cpu)->tid;
}
