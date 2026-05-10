/*
 * QRV Operating System.
 * Copyright (c) 2020-2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 *
 * SPDX-License-Identifier: Apache-2.0
 * See the Licenses/ directory at the project top for license texts.
 *
 * MK_KERTABLE — shared macro that emits the kernel-call dispatch table
 * entries.  Used by:
 *   - ker_call_tbl.c (the real dispatch table)
 *   - trace+instr/ker_instr.c (parallel trace-wrapper tables)
 */

#ifndef KER_CALL_TBL_H
#define KER_CALL_TBL_H

#define MK_KERTABLE(pref)	\
	pref##_nop,		\
	pref##_trace_event,	\
	pref##_ring0,		\
	pref##_dbgprint,	\
	pref##_bad,		\
	pref##_bad,		\
	pref##_bad,		\
				\
	pref##_sys_cpupage_get,	\
	pref##_sys_cpupage_set,	\
	pref##_bad,		\
				\
	pref##_msg_current,	\
	pref##_msg_sendv,	\
	pref##_msg_sendv,	\
	pref##_msg_error,	\
	pref##_msg_receivev,	\
	pref##_msg_replyv,	\
	pref##_msg_readv,	\
	pref##_msg_writev,	\
	pref##_msg_readwritev,	\
	pref##_msg_info,	\
	pref##_msg_sendpulse,	\
	pref##_msg_deliver_event,\
	pref##_msg_keydata,	\
	pref##_msg_readiov,	\
	pref##_msg_receivev,	\
	pref##_msg_verify_event,\
				\
	pref##_bad,		/* signal_kill — removed */	\
	pref##_bad,		/* signal_return — removed */	\
	pref##_bad,		/* signal_fault — removed */	\
	pref##_bad,		/* signal_action — removed */	\
	pref##_bad,		/* signal_procmask — removed */	\
	pref##_bad,		/* signal_suspend — removed */	\
	pref##_bad,		/* signal_waitinfo — removed */	\
	pref##_bad,		\
	pref##_bad,		\
				\
	pref##_channel_create,	\
	pref##_channel_destroy,	\
	pref##_channel_connect_attrs,	\
	pref##_bad,		\
				\
	pref##_connect_attach,	\
	pref##_connect_detach,	\
	pref##_connect_server_info,\
	pref##_connect_client_info,\
	pref##_connect_flags,	\
	pref##_bad,		\
	pref##_bad,		\
				\
	pref##_thread_create,	\
	pref##_thread_destroy,	\
	pref##_thread_destroyall,\
	pref##_thread_detach,	\
	pref##_thread_join,	\
	pref##_thread_cancel,	\
	pref##_thread_ctl,	\
	pref##_bad,		\
	pref##_bad,		\
				\
	pref##_interrupt_attach_thread,\
	pref##_bad,		\
	pref##_interrupt_detach,\
	pref##_interrupt_wait,	\
	pref##_interrupt_mask,	\
	pref##_interrupt_unmask,\
	pref##_bad,		\
	pref##_bad,		\
	pref##_bad,		\
	pref##_bad,		\
				\
	pref##_clock_time,	\
	pref##_clock_adjust,	\
	pref##_clock_period,	\
	pref##_clock_id,	\
	pref##_bad,		\
				\
	pref##_timer_create,	\
	pref##_timer_destroy,	\
	pref##_timer_settime,	\
	pref##_timer_info,	\
	pref##_timer_alarm,	\
	pref##_timer_timeout,	\
	pref##_bad,		\
	pref##_bad,		\
				\
	pref##_sync_create,	\
	pref##_sync_destroy,	\
	pref##_sync_mutex_lock,	\
	pref##_sync_mutex_unlock,\
	pref##_sync_condvar_wait,\
	pref##_sync_condvar_signal,\
	pref##_sync_sem_post,	\
	pref##_sync_sem_wait,	\
	pref##_sync_ctl,	\
	pref##_sync_mutex_revive,\
				\
	pref##_sched_get,	\
	pref##_sched_set,	\
	pref##_sched_yield,	\
	pref##_sched_info,	\
	pref##_bad,		\
				\
	pref##_net_cred,	\
	pref##_net_vtid,	\
	pref##_net_unblock,	\
	pref##_net_infoscoid,	\
	pref##_bad,		/* net_signal_kill — removed */	\
				\
	pref##_bad,		\
	pref##_bad,		\
                                \
        pref##_bad            /* mt_ctl */ \

#endif /* KER_CALL_TBL_H */
