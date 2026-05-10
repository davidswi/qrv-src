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

#ifndef _PATHMGR_PROTO_H
#define _PATHMGR_PROTO_H

#include <pathmgr_object.h>

struct object_funcs;

/* pathmgr_init.c */
void pathmgr_init(void);
int taskman_pathmgr_link(const char *path, uint32_t nd, pid_t pid, int chid, unsigned handle,
                         enum _file_type file_type, unsigned flags);

/* pathmgr_link.c */
extern const struct object_funcs server_funcs;
struct symlink_object;
int reply_symlink(resmgr_context_t * ctp, unsigned eflag, struct _io_connect_link_reply *link,
                  struct symlink_object *symlink, const char *path, const char *tail);
int pathmgr_dolink(resmgr_context_t * ctp, io_link_t * msg, void *handle, io_link_extra_t * extra);
int pathmgr_node2fullpath(tNode * node, char *path, int pathmax);

/* pathmgr_open.c */
int pathmgr_open(resmgr_context_t * ctp, io_open_t * msg, void *handle, void *extra);
int pathmgr_dounlink(resmgr_context_t * ctp, io_unlink_t * msg, void *handle, void *extra);
int pathmgr_domknod(resmgr_context_t * ctp, io_mknod_t * msg, void *handle, void *reserved);
int pathmgr_readlink(resmgr_context_t * ctp, io_readlink_t * msg, void *handle, void *extra);

/* pathmgr_remote.c */
int pathmgr_remote(resmgr_context_t * ctp, struct _io_connect *connect);

/* pathmgr_resolve.c */
int pathmgr_resolve(resmgr_context_t * ctp, struct _io_connect *connect);
struct node_entry *pathmgr_resolve_path(struct node_entry *node, struct _io_connect *connect,
                                        char *path, struct node_entry *root);
int pathmgr_resolve_servers(resmgr_context_t * ctp, struct node_entry *node,
                            struct _io_connect *connect, const char *path, struct node_entry *root);

tNode *pathmgr_node_alloc(const char *name, unsigned len);
tNode *pathmgr_node_lookup(tNode * nop, const char *path, unsigned flags, const char **result);
void pathmgr_node_detach(tNode * nop);
void pathmgr_node_detach_flags(tNode * nop, unsigned);
void pathmgr_node_unlink(tNode * nop);
void pathmgr_node_access(tNode * node);
void pathmgr_node_complete(tNode * node);
tNode *pathmgr_node_clone(tNode * node);
pid_t pathmgr_netmgr_pid(void);

tPathMgrObject *pathmgr_object_attach(tProcess * prp, tNode * nop, const char *path, int type, unsigned flags,
                              void *data);
void pathmgr_object_detach(tPathMgrObject * obp);
size_t pathmgr_object_pathname(tPathMgrObject * obp, size_t max, char *dest);
tPathMgrObject *pathmgr_object_clone(tPathMgrObject *);
void pathmgr_object_unclone(tPathMgrObject *);
void pathmgr_object_done(tPathMgrObject *);

tPathMgrObject *object_create(int type, void *extra, tProcess * prp);
int object_done(tPathMgrObject *);
size_t object_name(tPathMgrObject *, size_t, char *);
int object_devctl(resmgr_context_t *, io_devctl_t *, tPathMgrObject *);

#endif
