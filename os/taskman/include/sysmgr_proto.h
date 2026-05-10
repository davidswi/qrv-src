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

struct mem_ocb;
struct _rsrc_alloc;
struct proc_mux_lock;

/* message.c */
void message_init(void);
int message_start(void);
int proc_thread_pool_reserve(void);
int proc_thread_pool_reserve_done(void);

/* support.c */
tProcess *proc_lookup_pid(pid_t pid);
tProcess *proc_lock_pid(pid_t pid);
tProcess *proc_lock_parent(tProcess * prp);
void proc_unlock(tProcess * prp);
int proc_error(int ret, tProcess *);
int proc_isaccess(tProcess * prp, struct _msg_info *rcvinfo);
void *proc_object_alloc(tSoul * soulp);
void proc_object_free(tSoul * soulp, void *ptr);
int proc_status(resmgr_context_t * ctp, int status);
int rdecl proc_mux_lock(struct proc_mux_lock **mp);
int rdecl proc_mux_unlock(struct proc_mux_lock **mp);
int rdecl proc_mux_haslock(struct proc_mux_lock **mp, int owner);

/* proc_loader.c */
void loader_exit(resmgr_context_t * hdr, union proc_msg_union *msg, tProcess * prp);
void *loader_thread(void *lcp);
void *loader_load(void *lcp);

/* proc_termer.c */
void *terminator(void *lcp);

/* devnull.c */
void devnull_init(void);

/* devtty.c */
void devtty_init(void);

/* devstd.c */
void devstd_init(void);

/* devzero.c */
void devzero_init(void);
int devzero_check(const resmgr_io_funcs_t * funcs, mem_map_t * msg, void *h, tPathMgrObject ** pobp);

/* devmem.c */
int devmem_check(const resmgr_io_funcs_t * funcs, mem_map_t * msg, void *h, tPathMgrObject ** pobp);
int devmem_check_ocb_phys(resmgr_context_t * ctp, void *ocb);
int mem_open(resmgr_context_t * ctp, io_open_t * msg, void *handle, void *extra);
int tymem_open(resmgr_context_t * ctp, io_open_t * msg, void *handle, void *extra);
void devmem_init(void);

/* named semaphores */
void namedsem_init(void);

/* procfs.h */
int proc_debug_destroy(resmgr_context_t * ctp, tProcess * prp);
void proc_debug_attach(tProcess * prp);
void proc_debug_detach(tProcess * prp);
void procfs_init(void);

/* devtext.c */
void devtext_init(void);

/* bootimage.c */
void bootimage_init(void);

/* sysmgr_init.c */
void sysmgr_init(void);

/* rsrcdbmgr_init.c */
void rsrcdbmgr_init(void);
void rsrcdbmgr_destroy_process(tProcess * prp);
int rsrcdbmgr_proc_interface(void *list, unsigned count, int command);
int rsrcdbmgr_proc_query(struct _rsrc_alloc *list, int count, int start, int flags);
int rsrcdbmgr_proc_devno(char *name, dev_t * devno, int minor_request, int flags);

/* rsrcdbmgr_cmd.c */
int rsrcdbmgr_proc_query_name(struct _rsrc_alloc *list, int count, int start, char *name);

/* proc_read.c */
ssize_t proc_read(int fd, void *buff, ssize_t nbytes, off64_t off);

/* loader_elf.c */
struct loader_startup;
struct stat;
int elf_load(int fd, const char *path, struct loader_startup *lsp, struct stat *stat,
             struct inheritance *parms);
