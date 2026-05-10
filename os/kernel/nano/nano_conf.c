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
#include <confname.h>
#include <sys/conf.h>

static unsigned sc_nprocessors(int name)
{
    return num_processors;
}

const long kernel_conf_table[] = {
    _CONF_VALUE_NUM | _CONF_INDIRECT | _SC_CLK_TCK, (intptr_t) & clk_tck,
    _CONF_VALUE_MIN | _CONF_INDIRECT | _SC_OPEN_MAX, (intptr_t) & kopt.max_fds,
    _CONF_VALUE_MIN | _SC_NGROUPS_MAX, NGROUPS_MAX,
    _CONF_VALUE_NUM | _SC_SAVED_IDS, 1,
    _CONF_VALUE_NUM | _SC_NZERO, 20,
    _CONF_VALUE_NUM | _SC_RTSIG_MAX, (SIGRTMAX - SIGRTMIN) + 1,
    _CONF_VALUE_MIN | _SC_CHILD_MAX, PID_MASK - 2,
    _CONF_VALUE_MAX | _SC_THREAD_STACK_MIN, PTHREAD_STACK_MIN,
    _CONF_VALUE_NUM | _SC_THREAD_THREADS_MAX, VECTOR_MAX,
    _CONF_VALUE_NUM | _CONF_FCN | _SC_NPROCESSORS_CONF, (intptr_t) sc_nprocessors,
    _CONF_VALUE_NUM | _CONF_FCN | _SC_NPROCESSORS_ONLN, (intptr_t) sc_nprocessors,
    _CONF_VALUE_NUM | _SC_DELAYTIMER_MAX, DELAYTIMER_MAX,
    _CONF_VALUE_NUM | _SC_AIO_PRIO_DELTA_MAX, NUM_PRI - 1,
    _CONF_END
};

#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "ksymtab.h"
EXPORT_SYMBOL(kernel_conf_table);
#endif
