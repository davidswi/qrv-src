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

/* sysmgr_cmd.c */
int sysmgr_cmd(resmgr_context_t * ctp, sys_cmd_t * msg);

/* sysmgr_console.c */
int sysmgr_console(resmgr_context_t *ctp, sys_console_t *msg);

/* sysmgr_conf.c */
int sysmgr_conf(resmgr_context_t * ctp, sys_conf_t * msg);
int sysmgr_conf_set(pid_t pid, unsigned cmd, int name, long value, const char *str);
void sysmgr_conf_destroy(tProcess * prp);

/* procmgr_getsetid.c */
int procmgr_getsetid(resmgr_context_t * ctp, proc_getsetid_t * msg);

/* procmgr_init.c */
char *procmgr_init_objects(void);
void procmgr_init(void);

/* procmgr_misc.c */
struct loader_context *procmgr_context_alloc(unsigned msgsize, int state);
void procmgr_context_free(struct loader_context *lcp);
void procmgr_context_wait(tProcess * prp);
void procmgr_thread_attr(struct _thread_attr *attr, struct loader_context *lcp,
                         resmgr_context_t * ctp);

/* procmgr_setpgid.c */
int procmgr_setpgid(resmgr_context_t * ctp, proc_setpgid_t * msg);

/* procmgr_fork.c */
int procmgr_fork(resmgr_context_t * ctp, proc_fork_t * msg);

/* procmgr_spawn.c */
int procmgr_spawn(resmgr_context_t * ctp, void *vmsg);
struct loader_context *procmgr_exec(resmgr_context_t * ctp, void *msg, tProcess * prp);

/* procmgr_pspawn.c (POSIX) */
int procmgr_pspawn(resmgr_context_t * ctp, void *vmsg);

/* procmgr_coredump.c */
int procmgr_coredump(message_context_t * ctp, int code, unsigned flags, void *handle);

/* procmgr_stack.c */
int procmgr_stack(message_context_t * ctp, int code, unsigned flags, void *handle);
void procmgr_stack_executable(int enable);

/* procmgr_guardian.c */
int procmgr_msg_guardian(resmgr_context_t * ctp, proc_guardian_t * msg);

/* procmgr_resource.c */
int procmgr_msg_resource(resmgr_context_t * ctp, void *msg);

/* procmgr_session.c */
int procmgr_sleader_detach(tProcess * prp);
int procmgr_msg_session(resmgr_context_t * ctp, proc_session_t * msg);

/* procmgr_daemon.c */
int procmgr_msg_daemon(resmgr_context_t * ctp, proc_daemon_t * msg);

/* procmgr_event.c */
void procmgr_event_destroy(tProcess * prp);
int procmgr_event(resmgr_context_t * ctp, proc_event_t * msg);
void procmgr_trigger(unsigned flags);

/* procmgr_umask.c */
int procmgr_umask(resmgr_context_t * ctp, proc_umask_t * msg);

/* procmgr_wait.c */
struct wait_entry;
int procmgr_wait_check(tProcess * prp, tProcess * parent, struct wait_entry *wap, int event);
int procmgr_wait(resmgr_context_t * ctp, proc_wait_t * msg);
int procmgr_stop_or_cont(message_context_t * ctp, int code, unsigned flags, void *handle);
void procmgr_nozombie(tProcess * prp, int status);

/* procmgr_syschan.c */
int procmgr_syschan(resmgr_context_t *ctp, proc_syschan_t *msg);

/* procmgr_detach.c */
int procmgr_msg_detach(resmgr_context_t *ctp, proc_detach_t *msg);

/* procmgr_kill.c */
int procmgr_msg_kill(resmgr_context_t *ctp, proc_kill_t *msg);

/* procmgr_exit.c */
int procmgr_exit(resmgr_context_t *ctp, union proc_msg_union *msg);
int procmgr_term(message_context_t *ctp, int code, unsigned flags, void *handle);
