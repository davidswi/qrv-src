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

#ifndef __KERNEL_DEBUG
#define __KERNEL_DEBUG

#include <sys/debug.h>

// Internal data structure used between procfs and kerext
typedef struct debug_breaklist {
    int offset;                 //Offset at which to start
    int count;                  //IN: Number to fill OUT: Number filled
    int total_count;            //Total number of breakpoints (only filled in for offset == 0)
    debug_break_t *breakpoints; //Space for at least count breakpoints
} debug_breaklist_t;


union qrv_debug_data {
    debug_process_t process;
    debug_thread_t thread;
    debug_greg_t greg;
    debug_fpreg_t fpreg;
    debug_altreg_t altreg;
    debug_perfreg_t perfreg;
    debug_run_t run;
    debug_break_t brk;
    debug_breaklist_t brklist;
    uint32_t flags;
};

enum qrv_debug_request {
    QRV_DEBUG_PROCESS_INFO,     // pid,na,debug_process_t
    QRV_DEBUG_THREAD_INFO,      // pid,tid,debug_thread_t
    QRV_DEBUG_GET_GREG,         // pid,tid,debug_greg_t
    QRV_DEBUG_SET_GREG,         // pid,tid,debug_greg_t
    QRV_DEBUG_GET_FPREG,        // pid,tid,debug_fpreg_t
    QRV_DEBUG_SET_FPREG,        // pid,tid,debug_fpreg_t
    QRV_DEBUG_STOP,             // pid,na,debug_thread_t
    QRV_DEBUG_RUN,              // pid,na,debug_run_t
    QRV_DEBUG_CURTHREAD,        // pid,tid,NULL
    QRV_DEBUG_FREEZE,           // pid,tid,NULL
    QRV_DEBUG_THAW,             // pid,tid,NULL
    QRV_DEBUG_BREAK,            // pid,na,debug_break_t
    QRV_DEBUG_SET_FLAG,         // pid,na,uint32_t
    QRV_DEBUG_CLEAR_FLAG,       // pid,na,uint32_t
    QRV_DEBUG_GET_ALTREG,       // pid,tid,debug_altreg_t
    QRV_DEBUG_SET_ALTREG,       // pid,tid,debug_altreg_t
    QRV_DEBUG_GET_PERFREG,      // pid,tid,
    QRV_DEBUG_SET_PERFREG,      // pid,tid,
    QRV_DEBUG_GET_BREAKLIST,    // pid,na,debug_break_list_t
};

#endif
