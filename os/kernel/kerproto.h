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

/*
 * Prototypes that are private to the kernel itself.
 */

int kdecl ker_bad(tThread * act, struct kerargs_null *kap);
int kdecl ker_nop(tThread * act, struct kerargs_null *kap);
int kdecl ker_sys_cpupage_get(tThread * act, struct kerargs_sys_cpupage_get *kap);
int kdecl ker_sys_cpupage_set(tThread * act, struct kerargs_sys_cpupage_set *kap);
int kdecl ker_dbgprint(tThread * act, struct kerargs_dbgprint *kap);

int kdecl ker_channel_create(tThread * act, struct kerargs_channel_create *kap);
int kdecl ker_channel_destroy(tThread * act, struct kerargs_channel_destroy *kap);
int kdecl ker_channel_connect_attrs(tThread * act, struct kerargs_channel_connect_attr *kap);

int kdecl ker_connect_attach(tThread * act, struct kerargs_connect_attach *kap);
int kdecl ker_connect_detach(tThread * act, struct kerargs_connect_detach *kap);
int kdecl ker_connect_client_info(tThread * act, struct kerargs_connect_client_info *kap);
int kdecl ker_connect_server_info(tThread * act, struct kerargs_connect_server_info *kap);
int kdecl ker_connect_flags(tThread * act, struct kerargs_connect_flags *kap);

int kdecl ker_msg_sendv(tThread * act, struct kerargs_msg_sendv *kap);
int kdecl ker_msg_receivev(tThread * act, struct kerargs_msg_receivev *kap);
int kdecl ker_msg_replyv(tThread * act, struct kerargs_msg_replyv *kap);
int kdecl ker_msg_sendpulse(tThread * act, struct kerargs_msg_sendpulse *kap);
int kdecl ker_msg_error(tThread * act, struct kerargs_msg_error *kap);
int kdecl ker_msg_readv(tThread * act, struct kerargs_msg_readv *kap);
int kdecl ker_msg_readwritev(tThread * act, struct kerargs_msg_readwritev *kap);
int kdecl ker_msg_readiov(tThread * act, struct kerargs_msg_readiov *kap);
int kdecl ker_msg_writev(tThread * act, struct kerargs_msg_writev *kap);
int kdecl ker_msg_info(tThread * act, struct kerargs_msg_info *kap);
int kdecl ker_msg_deliver_event(tThread * act, struct kerargs_msg_deliver_event *kap);
int kdecl ker_msg_verify_event(tThread * act, struct kerargs_msg_verify_event *kap);
int kdecl ker_msg_keydata(tThread * act, struct kerargs_msg_keydata *kap);
int kdecl ker_msg_current(tThread * act, struct kerargs_msg_current *kap);

int kdecl ker_thread_create(tThread * act, struct kerargs_thread_create *kap);
int kdecl ker_thread_destroy(tThread * act, struct kerargs_thread_destroy *kap);
int kdecl ker_thread_destroyall(tThread * act, struct kerargs_null *kap);
int kdecl ker_thread_detach(tThread * act, struct kerargs_thread_detach *kap);
int kdecl ker_thread_join(tThread * act, struct kerargs_thread_join *kap);
int kdecl ker_thread_cancel(tThread * act, struct kerargs_thread_cancel *kap);
int kdecl ker_thread_ctl(tThread * act, struct kerargs_thread_ctl *kap);
int kerop_thread_ctl(tThread * act, tThread * op, struct kerargs_thread_ctl *kap);

int kdecl ker_interrupt_attach_thread(tThread *act, struct kerargs_interrupt_attach_thread *kap);
int kdecl ker_interrupt_detach(tThread *act, struct kerargs_interrupt_detach *kap);
int kdecl ker_interrupt_wait(tThread * act, struct kerargs_interrupt_wait *kap);
int kdecl ker_interrupt_mask(tThread * act, struct kerargs_interrupt_mask *kap);
int kdecl ker_interrupt_unmask(tThread * act, struct kerargs_interrupt_unmask *kap);

int kdecl ker_sched_get(tThread * act, struct kerargs_sched_get *kap);
int kdecl ker_sched_set(tThread * act, struct kerargs_sched_set *kap);
int kdecl ker_sched_yield(tThread * act, struct kerargs_null *kap);
int kdecl ker_sched_info(tThread * act, struct kerargs_sched_info *kap);

int kdecl ker_clock_time(tThread * act, struct kerargs_clock_time *kap);
int kdecl ker_clock_adjust(tThread * act, struct kerargs_clock_adjust *kap);
int kdecl ker_clock_period(tThread * act, struct kerargs_clock_period *kap);
int kdecl ker_clock_id(tThread * act, struct kerargs_clock_id *kap);

int kdecl ker_timer_create(tThread * act, struct kerargs_timer_create *kap);
int kdecl ker_timer_destroy(tThread * act, struct kerargs_timer_destroy *kap);
int kdecl ker_timer_settime(tThread * act, struct kerargs_timer_settime *kap);
int kdecl ker_timer_info(tThread * act, struct kerargs_timer_info *kap);
int kdecl ker_timer_alarm(tThread * act, struct kerargs_timer_alarm *kap);
int kdecl ker_timer_timeout(tThread * act, struct kerargs_timer_timeout *kap);

int kdecl ker_sync_create(tThread * act, struct kerargs_sync_create *kap);
int kdecl ker_sync_destroy(tThread * act, struct kerargs_sync_destroy *kap);
int kdecl ker_sync_mutex_lock(tThread * act, struct kerargs_sync_mutex_lock *kap);
int kdecl ker_sync_mutex_unlock(tThread * act, struct kerargs_sync_mutex_unlock *kap);
int kdecl ker_sync_mutex_revive(tThread * act, struct kerargs_sync_mutex_revive *kap);
int kdecl ker_sync_ctl(tThread * act, struct kerargs_sync_ctl *kap);
int kdecl ker_sync_condvar_wait(tThread * act, struct kerargs_sync_condvar_wait *kap);
int kdecl ker_sync_condvar_signal(tThread * act, struct kerargs_sync_condvar_signal *kap);
int kdecl ker_sync_sem_wait(tThread * act, struct kerargs_sync_sem_wait *kap);
int kdecl ker_sync_sem_post(tThread * act, struct kerargs_sync_sem_post *kap);

int kdecl ker_net_cred(tThread * act, struct kerargs_net_cred *kap);
int kdecl ker_net_vtid(tThread * act, struct kerargs_net_vtid *kap);
int kdecl ker_net_unblock(tThread * act, struct kerargs_net_unblock *kap);
int kdecl ker_net_infoscoid(tThread * act, struct kerargs_net_infoscoid *kap);

int kdecl ker_trace_event(tThread * act, struct kerargs_trace_event *kap);

int kdecl ker_ring0(tThread * act, struct kerargs_ring0 *kap);

void rdecl kererr(tThread * thp, int err);
void rdecl kerunerr(tThread * thp);
int rdecl kerisroot(tThread * thp);
int rdecl kerisusr(tThread * thp, tProcess * dst);

int rdecl kerschedok(tThread * thp, int policy, const struct sched_param *param);
int kercall_attach(unsigned callnum, int kdecl(*func) ());
void ker_start(void);
void sync_mutex_lock(tThread * act, sync_t * sync, int flags);
void sync_mutex_unlock(tThread * act, sync_t * sync, unsigned incr);
void mutex_holdlist_add(tThread *, tSync *);
void mutex_holdlist_rem(tSync *);
int mutex_set_prioceiling(tSync * syp, unsigned ceiling, unsigned *ceiling_old);
void rdecl thread_specret(tThread * thp);

/* Pulse-based replacement for SIGCHLD — implemented in taskman */
void pulse_notify_proc_terminated(tProcess *parent, tProcess *prp);

/* Unconditional process kill (replaces SIGKILL) — implemented in taskman */
void process_destroy(tProcess *prp, pid_t killer_pid);

void heap_init(size_t);
int crit_sfree(void *p, size_t size);

const struct sigevent *clock_handler(void *, int id);
void clock_ticker(void);
void fpu_init(void);
struct sigevent *fpu_exception();
struct sigevent *fpu_switch();
int rdecl begin_fp_emulation(tThread * act);
uintptr_t rdecl fpu_emulation_prep(CPU_REGISTERS *, tThread * act, int size);

void init_cpu(void);
void init_traps(void);
void init_objects(void);
void init_memmgr(void);
void emm_init_mem(int phase);
void init_smp(void);
tDispatch *init_scheduler_default();

void rdecl clock_resolution(unsigned long nsec);
void clock_start(unsigned long nsec);

void idle(void);
void ker_start_taskman(void);

void _smpstart(void);
void cpu_idle(unsigned cpu);
void __attribute__((noreturn)) idle_run_thread(tThread *thp);
tThread *idle_pick_thread(unsigned cpu);
void idle_thread_init(tThread *thp);

void rdecl interrupt_init(void);
int rdecl interrupt_attach(unsigned level,
                           const struct sigevent *(*handler)(void *area, int id),
                           void *area, unsigned flags);
void rdecl interrupt_detach_entry(tProcess * prp, unsigned index);
int rdecl interrupt_mask(unsigned level, tInterrupt * itp);
int rdecl interrupt_unmask(unsigned level, tInterrupt * itp);
int rdecl interrupt_mask_vector(unsigned vector, int id);
int rdecl interrupt_unmask_vector(unsigned vector, int id);
int rdecl get_interrupt_level(tThread * act, unsigned vector);

unsigned (xferiov_pos) (CPU_REGISTERS * regs);
int (xferiov) (tThread * sthp, iov_t * dst, iov_t * src, int dparts, int sparts, unsigned doff, unsigned soff);

int (xfermsg) (tThread * dthp, tThread * sthp, unsigned doff, unsigned soff);
int (xferpulse) (tThread * dthp, iov_t * dst, int parts, uint32_t code, uintptr_t value, int32_t scoid);
int (xferlen) (tThread * thp, iov_t * iov, int parts);
int (xfer_memcpy) (void *dst, const void *src, size_t len);
int (xfer_cpy_diov) (tThread * thpd, iov_t * dst, uint8_t * saddr, int dparts, size_t slen);
int (xfer_memchk) (uintptr_t bound, const iov_t * iov, size_t iov_len);
void xfer_restart(tThread * thp, CPU_REGISTERS * regs);
void xfer_async_restart(tThread * thp, CPU_REGISTERS * regs);

void __attribute__((noreturn)) __ker_exit(void);
int __pagefault_handler(int faultcode, void *faultaddr, tThread * thp);
struct sigevent *reboot_handler();

void kernel_init(int argc, char *argv[], char *environ[]);

int rdecl cpu_debug_sstep(tDebug * dep, tThread * thp);
int rdecl cpu_debug_brkpt(tDebug * dep, tBreakpoint * bpp);
void rdecl cpu_debug_attach_brkpts(tDebug * dep);
void rdecl cpu_debug_detach_brkpts(tDebug * dep);
int rdecl cpu_debug_fault(tDebug * dep, tThread * thp, siginfo_t * info, unsigned *pflags);
int rdecl cpu_debug_get_altregs(tThread * thp, debug_altreg_t * regs);
int rdecl cpu_debug_set_altregs(tThread * thp, debug_altreg_t * regs);
int rdecl cpu_debug_set_perfregs(tThread * thp, debug_perfreg_t * regs);
int rdecl cpu_debug_get_perfregs(tThread * thp, debug_perfreg_t * regs);

void halt(void);

int rdecl within_syspage(uintptr_t vaddr, unsigned size);

int rdecl synchash_add(tPathMgrObject * obp, paddr_t addr, tSync * syp);
tSync *rdecl synchash_lookup(tPathMgrObject * obp, paddr_t addr);
void rdecl synchash_rem(paddr_t addr, tPathMgrObject * obp, paddr_t addr1, paddr_t addr2, tProcess * prp,
                        void *vaddr);

uint32_t exe_pt_event_h(ehandler_data_t *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
uint32_t exe_event_h(ehandler_data_t *, uint32_t, uint32_t, uint32_t);
uint32_t exe_pt_event_h_buff(ehandler_data_t *, uint32_t, uint32_t, uint32_t, void *, uint32_t);
uint32_t exe_event_h_buff(int, ehandler_data_t *, uint32_t, void *, uint32_t);
int trace_event(uint32_t *);
void add_ktrace_int_handler_enter(tIntrLevel *, tInterrupt *);
void add_ktrace_int_handler_exit(tIntrLevel *, const struct sigevent *);
void add_ktrace_int_enter(tIntrLevel *);
void add_ktrace_int_exit(tIntrLevel *);
void time_em(uint32_t, uint32_t);
int trace_flushbuffer(void);
void destroy_eh(tProcess *);
void add_trace_string(uint32_t header, const char *fmt, ...);
void add_trace_d1_string(uint32_t header, uint32_t d_1, const char *fmt, ...);
void add_trace_d2_string(uint32_t header, uint32_t d_1, uint32_t d_2, const char *fmt, ...);
int add_trace_event(unsigned code, unsigned data_0, unsigned data_1, unsigned data_2);
void add_trace_buffer(uint32_t header, uint32_t * b_p, unsigned len);
void add_trace_iovs(uint32_t header, iov_t * iovs, unsigned iovlen);
void add_ktrace_event(unsigned event, tThread * thp);
void th_em_st(tThread * thp, uint32_t s, unsigned cpu);
void th_em_cd(tThread * thp, uint32_t s, uint32_t c);
void th_em_name(tThread * thp);
void vth_em_cd(tThread * vthp, uint32_t s, uint32_t c);
void vth_em_st(tThread * vthp, uint32_t s);
void pr_em_create(tProcess * prp, pid_t pid);
void pr_em_destroy(tProcess * prp, pid_t pid);
void pr_em_create_name(tProcess * prp);
void pr_em_destroy_name(tProcess * prp);
void comm_em(tThread * thp, tConnect * cop, uint32_t id, uint32_t ev);
void comm_exe_em(tConnect * cop, uint32_t id, uint32_t ev);
/* comm_em_signal removed — signals eliminated */
void trace_emit_th_state(tThread * thp, int state);
void trace_emit_sys_aps_name(uint32_t id, char *name);
void trace_emit_sys_aps_budgets(uint32_t id, uint32_t percent, uint32_t critical);
void trace_emit_sys_aps_bankruptcy(uint32_t id, pid_t pid, int32_t tid);
void trace_emit_address(tThread * thp, unsigned vaddr);

void waitpage_status_get(tThread * thp, debug_thread_t * dtp);


uint64_t get_nsec_since_block(tThread * thp);    //in nano_debug.c

//CPU specific things
void cpu_syspage_init(void);
void cpu_interrupt_init(unsigned);
void cpu_thread_init(tThread * act, tThread * thp, int align);
void cpu_thread_waaa(tThread * thp);
void cpu_thread_priv(tThread * thp);
void cpu_thread_align_fault(tThread * thp);
void cpu_thread_destroy(tThread * thp);
/* cpu_signal_save/restore removed — signals eliminated */
void cpu_intr_attach(tInterrupt * itp, tThread * thp);
void cpu_greg_load(tThread * thp, CPU_REGISTERS * regs);
void cpu_process_init(tThread * thp, uintptr_t pc, uintptr_t sp);
void cpu_reboot(void);
void cpu_shutdown(void);
void cpu_start_others(uintptr_t start);
void plic_init(void);
void plic_inithart(void);
void cpu_force_fpu_save(tThread * thp);
void cpu_invoke_func(tThread *, uintptr_t);
void cpu_mutex_adjust(tThread *);
void cpu_thread_enter_umode(tThread * thp);

//Routines that get called from outside the kernel
int outside_intr_mask(unsigned vector, int id);
int outside_intr_unmask(unsigned vector, int id);
void outside_intr_lock(struct intrspin *);
void outside_intr_unlock(struct intrspin *);
int outside_trace_event(int *);
int outside_kd_request(union kd_request *);
unsigned outside_vaddr_to_paddr(struct kdebug_entry *entry, uintptr_t vaddr, paddr64_t * paddr,
                                paddr64_t * size);
int outside_kdebug_path(struct kdebug_entry *, char *, int);


//Hook routines that the kernel calls
void hook_idle(uint64_t *, struct qtime_entry *, tInterrupt *);
struct sigevent *hook_trace(void *, tInterrupt *);

int rdecl net_sendmsg(tThread * act, tConnect * cop, unsigned prio);
int rdecl net_send_pulse(tThread * act, tConnect * cop, unsigned coid, unsigned prio, int code, int value);
/* net_deliver_signal removed — signals eliminated */

unsigned cpu_perfreg_id(void);
void rdecl cpu_save_perfregs(void *);
void rdecl cpu_restore_perfregs(void *);
void rdecl cpu_free_perfregs(tThread * thp);
void rdecl cpu_debug_init_perfregs(void);
//int  rdecl    cpu_alloc_perfregs(tThread *thp);

int rdecl msgreceive_gbl(tThread * act, tChannelGbl * chp, void *msg, size_t size,
                         struct _msg_info *info, tConnect * cop, int coid);
int rdecl msgsend_gbl(tThread * act, tConnect * cop, void *msg, size_t size, unsigned priority,
                      int coid);
#ifdef CONFIG_ASYNC_MSG
int rdecl msgsend_async(tThread * act, tConnect * cop);
int rdecl msgreceive_async(tThread * act, tChannelAsync * chp, iov_t * iov, unsigned parts);
#endif

int (rcvmsg) (tThread * dthp, tProcess * sprp, void *destp, int destparts, void *srcp, int srcparts);

#undef MMF
#define MMF(r, f, p, e)		MMF_PROTO(r, f, p, e)
MM_FUNCS(emm)

#ifdef CONFIG_DEBUG_PRIL
void *rdecl pril_first(tPrilHead *);
void *rdecl pril_next(void *);
#else
#define pril_first(ph)	((void *)(ph)->data)
#define pril_next(p)	((void *)(p)->next.pril)
#endif

void *rdecl pril_next_prio(void *);
void *rdecl pril_find_insertion(tPrilHead *, unsigned);
void rdecl pril_add(tPrilHead *, void *);
void rdecl pril_rem(tPrilHead *, void *);
void rdecl pril_update_register(tPrilHead *, struct pril_update *);
void rdecl pril_update_unregister(tPrilHead *, struct pril_update *);

/* arch-provided */
uint64_t ClockCycles(void);

