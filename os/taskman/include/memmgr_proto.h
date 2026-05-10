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

#ifndef _MEMMGR_PROTO_H
#define _MEMMGR_PROTO_H

#include <pathmgr_object.h>

/* memmgr_init.c */
void memmgr_init(void);
int memmgr_resize(tPathMgrObject * obp, size_t size);
extern const struct object_funcs mem_funcs;

/* memmgr_map.c */
int memmgr_find_object(resmgr_context_t * ctp, tProcess * prp, int fd, mem_map_t * msg,
                       tPathMgrObject ** obpp);
int memmgr_map(resmgr_context_t * ctp, tProcess * prp, mem_map_t * msg);

/* memmgr_ctrl.c */
int memmgr_ctrl(tProcess * prp, mem_ctrl_t * msg);

/* memmgr_info.c */
int memmgr_info(resmgr_context_t * ctp, tProcess * prp, mem_info_t * msg);

/* memmgr_offset.c */
int memmgr_offset(resmgr_context_t * ctp, tProcess * prp, mem_offset_t * msg);

/* memmgr_debug_info.c */
int memmgr_debug_info(resmgr_context_t * ctp, tProcess * prp, mem_debug_info_t * msg);

/* memmgr_fd.c */
void memmgr_fd_init(void);
int memmgr_open_fd(resmgr_context_t * ctp, tProcess *, mem_map_t * msg, tPathMgrObject ** obp);
int memmgr_fd_compact(void);
int memmgr_fd_setname(tPathMgrObject * obp, char *name);

/* memmgr_support.c */
int rdecl proc_rlock_adp(tProcess *);
int rdecl proc_wlock_adp(tProcess *);
int rdecl proc_unlock_adp(tProcess *);
int rdecl proc_rlock_promote_adp(tProcess *);
void rdecl proc_lock_owner_mark(tProcess *);
int rdecl proc_lock_owner_check(tProcess *, pid_t, unsigned);

int memmgr_tymem_open(const char *path, int oflags, tPathMgrObject ** obpp, tProcess * prp);
void memmgr_tymem_close(tPathMgrObject * obp);

#endif
