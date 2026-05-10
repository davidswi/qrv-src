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
#include <stddef.h>
#include <sys/syspage.h>
#include <sys/fault.h>
#include <sys/perfregs.h>
#include <mkasmoff.h>


/* _sighandler_info asmoff entries removed — signal subsystem eliminated */

COMMENT("object siginfo_t");
VALUE(SIGINFO_SIGNO, offsetof(siginfo_t, si_signo));
VALUE(SIGINFO_SIGCODE, offsetof(siginfo_t, si_code));
VALUE(SIGINFO_SIGVALUE, offsetof(siginfo_t, si_value));

COMMENT("object PROCESS");
VALUE(DEBUGGER, offsetof(tProcess, debugger));
VALUE(PLS, offsetof(tProcess, pls));
VALUE(CANSTUB, offsetof(tProcess, canstub));
VALUE(BOUNDARY_ADDR, offsetof(tProcess, boundary_addr));
VALUE(KDEBUG, offsetof(tProcess, kdebug));
VALUE(MEMORY, offsetof(tProcess, memory));
VALUE(PID, offsetof(tProcess, pid));
VALUE(PFLAGS, offsetof(tProcess, flags));

COMMENT("object THREAD");
VALUE(TFLAGS, offsetof(tThread, flags));
VALUE(QRV_FLG_THR_SIG_ACTIVE, QRV_FLG_THR_SIG_ACTIVE);
VALUE(QRV_FLG_THR_SIGWAITINFO, QRV_FLG_THR_SIGWAITINFO);
VALUE(QRV_FLG_THR_NANOSLEEP, QRV_FLG_THR_NANOSLEEP);
VALUE(QRV_FLG_THR_SIGSUSPEND, QRV_FLG_THR_SIGSUSPEND);
VALUE(QRV_FLG_THR_RCVINFO, QRV_FLG_THR_RCVINFO);
VALUE(QRV_FLG_THR_WAAA, QRV_FLG_THR_WAAA);
VALUE(QRV_FLG_THR_TO_BE_STOPPED, QRV_FLG_THR_TO_BE_STOPPED);
VALUE(QRV_FLG_THR_JOIN, QRV_FLG_THR_JOIN);
VALUE(QRV_FLG_THR_ACQUIRE_MUTEX, QRV_FLG_THR_ACQUIRE_MUTEX);
VALUE(QRV_FLG_THR_V86, QRV_FLG_THR_V86);
VALUE(QRV_FLG_THR_SPECRET_MASK, QRV_FLG_THR_SPECRET_MASK);
VALUE(QRV_FLG_THR_KCALL_ACTIVE, QRV_FLG_THR_KCALL_ACTIVE);
VALUE(QRV_FLG_THR_KERERR_SET, QRV_FLG_THR_KERERR_SET);
VALUE(QRV_FLG_THR_ALIGN_FAULT, QRV_FLG_THR_ALIGN_FAULT);
VALUE(QRV_FLG_THR_BUFF_MSG, QRV_FLG_THR_BUFF_MSG);
VALUE(QRV_FLG_THR_SHORT_MSG, QRV_FLG_THR_SHORT_MSG);
VALUE(QRV_FLG_THR_PULSE, QRV_FLG_THR_PULSE);
VALUE(QRV_FLG_THR_IOPRIV, QRV_FLG_THR_IOPRIV);
VALUE(ITFLAGS, offsetof(tThread, internal_flags));
#if CONFIG_PROCESSORS_MAX > 1 && defined(CONFIG_SMP_MSGOPT)
VALUE(QRV_ITF_MSG_DELIVERY, QRV_ITF_MSG_DELIVERY);
#endif
VALUE(ATFLAGS, offsetof(tThread, async_flags));
VALUE(QRV_ATF_TIMESLICE, QRV_ATF_TIMESLICE);
VALUE(QRV_ATF_FPUSAVE_ALLOC, QRV_ATF_FPUSAVE_ALLOC);
VALUE(QRV_ATF_SMP_RESCHED, QRV_ATF_SMP_RESCHED);
VALUE(QRV_ATF_SMP_EXCEPTION, QRV_ATF_SMP_EXCEPTION);
VALUE(QRV_ATF_WAIT_FOR_KER, QRV_ATF_WAIT_FOR_KER);
VALUE(QRV_ATF_REGCTX_ALLOC, QRV_ATF_REGCTX_ALLOC);
VALUE(QRV_ATF_FORCED_KERNEL, QRV_ATF_FORCED_KERNEL);
VALUE(QRV_ATF_WATCHPOINT, QRV_ATF_WATCHPOINT);
VALUE(PRIORITY, offsetof(tThread, priority));
VALUE(TLS, offsetof(tThread, un.lcl.tls));
VALUE(PROCESS, offsetof(tThread, process));
VALUE(STATE, offsetof(tThread, state));
VALUE(SYSCALL, offsetof(tThread, syscall));
VALUE(STATE_WAITPAGE, STATE_WAITPAGE);
VALUE(ASPACE_PRP, offsetof(tThread, aspace_prp));
VALUE(BLOCKED_ON, offsetof(tThread, blocked_on));
VALUE(RESTART, offsetof(tThread, restart));
VALUE(TIMEOUT_FLAGS, offsetof(tThread, timeout_flags));
VALUE(FPUDATA, offsetof(tThread, fpudata));
VALUE(CPUDATA, offsetof(tThread, cpu));
VALUE(REG_OFF, offsetof(tThread, reg));
VALUE(ARGS, offsetof(tThread, args));
VALUE(ARGS_SMSG, offsetof(tThread, args.ms.smsg));
VALUE(ARGS_RMSG, offsetof(tThread, args.ms.rmsg));
VALUE(ARGS_SPARTS, offsetof(tThread, args.ms.sparts));
VALUE(ARGS_RPARTS, offsetof(tThread, args.ms.rparts));
VALUE(ARGS_MSGLEN, offsetof(tThread, args.ms.msglen));
VALUE(ARGS_ASYNC_IP, offsetof(tThread, args.async.save_ip));
VALUE(ARGS_ASYNC_TYPE, offsetof(tThread, args.async.save_type));
VALUE(ARGS_ASYNC_CODE, offsetof(tThread, args.async.code));
VALUE(ARGS_ASYNC_FAULT_TYPE, offsetof(tThread, args.async.fault_type));
VALUE(ARGS_ASYNC_FAULT_ADDR, offsetof(tThread, args.async.fault_addr));
VALUE(SIZEOF_THREAD, sizeof(tThread));

COMMENT("object PULSE");
VALUE(PULSE_NEXT, offsetof(tPulse, next));
VALUE(PULSE_TYPE, offsetof(tPulse, type));
VALUE(PULSE_PRIORITY, offsetof(tPulse, priority));
VALUE(PULSE_COUNT, offsetof(tPulse, count));
VALUE(PULSE_CODE, offsetof(tPulse, code));
VALUE(PULSE_VALUE, offsetof(tPulse, value));
VALUE(PULSE_ID, offsetof(tPulse, id));

COMMENT("object INTERRUPT");
VALUE(INTR_NEXT, offsetof(tInterrupt, next));
VALUE(INTR_THREAD, offsetof(tInterrupt, thread));
VALUE(INTR_LEVEL, offsetof(tInterrupt, level));
VALUE(INTR_HANDLER, offsetof(tInterrupt, handler));
VALUE(INTR_AREA, offsetof(tInterrupt, area));
VALUE(INTR_ID, offsetof(tInterrupt, id));
VALUE(INTR_MASK_COUNT, offsetof(tInterrupt, mask_count));
VALUE(INTR_CPU, offsetof(tInterrupt, cpu));

COMMENT("object INTRLEVEL");
VALUE(INTRLEVEL_QUEUE, offsetof(tIntrLevel, queue));
VALUE(INTRLEVEL_INFO, offsetof(tIntrLevel, info));
VALUE(INTRLEVEL_LBASE, offsetof(tIntrLevel, level_base));
VALUE(INTRLEVEL_MCOUNT, offsetof(tIntrLevel, mask_count));
VALUE(SIZEOF_INTRLEVEL, sizeof(tIntrLevel));
VALUE(LOG2_SIZEOF_INTRLEVEL, LOG2_SIZEOF_INTRLEVEL);

COMMENT("object IOV");
VALUE(IOV_ADDR, offsetof(iov_t, iov_base));
VALUE(IOV_LEN, offsetof(iov_t, iov_len));
VALUE(SIZEOF_IOV, sizeof(iov_t));

COMMENT("object memmgr_entry");
VALUE(SIZEOF_MEMMGR_ENTRY, sizeof(struct memmgr_entry));
VALUE(MEMMGR_ASPACE, offsetof(struct memmgr_entry, aspace));
VALUE(MEMMGR_FAULT, offsetof(struct memmgr_entry, fault));

COMMENT("object thread_local_storage");
VALUE(TLS_STACKADDR, offsetof(struct _thread_local_storage, __stackaddr));
VALUE(TLS_FPUEMU_DATA, offsetof(struct _thread_local_storage, __fpuemu_data));

COMMENT("object thread_local_storage");
VALUE(PLS_MATHEMULATOR, offsetof(struct _process_local_storage, __mathemulator));

COMMENT("object fault_info");
VALUE(SIZEOF_FAULT_INFO, sizeof(struct fault_info));
VALUE(FI_PRP, offsetof(struct fault_info, prp));
VALUE(FI_VADDR, offsetof(struct fault_info, vaddr));
VALUE(FI_SIGCODE, offsetof(struct fault_info, sigcode));

COMMENT("misc manifests");
VALUE(IPI_RESCHED, IPI_RESCHED);
VALUE(IPI_TIMESLICE, IPI_TIMESLICE);
VALUE(IPI_TLB_FLUSH, IPI_TLB_FLUSH);
VALUE(IPI_TLB_SAFE, IPI_TLB_SAFE);
VALUE(IPI_CONTEXT_SAVE, IPI_CONTEXT_SAVE);
VALUE(IPI_CHECK_INTR, IPI_CHECK_INTR);
VALUE(IPI_INTR_MASK, IPI_INTR_MASK);
VALUE(IPI_INTR_UNMASK, IPI_INTR_UNMASK);
VALUE(IPI_CLOCK_LOAD, IPI_CLOCK_LOAD);
VALUE(IPI_PARKIT, IPI_PARKIT);
VALUE(INTR_FLAG_SMP_BROADCAST_MASK, INTR_FLAG_SMP_BROADCAST_MASK);
VALUE(INTR_FLAG_SMP_BROADCAST_UNMASK, INTR_FLAG_SMP_BROADCAST_UNMASK);
VALUE(PROCESSORS_MAX, PROCESSORS_MAX);
VALUE(USER_CPUPAGE_PTR, offsetof(struct system_private_entry, user_cpupageptr));
VALUE(PULSE_SIZE, sizeof(struct _pulse));
VALUE(SIZEOF_REG, sizeof(CPU_REGISTERS));
VALUE(KER_ENTRY_SIZE, KER_ENTRY_SIZE);
VALUE(KERERR_SKIPAHEAD, KERERR_SKIPAHEAD);
VALUE(ENOSYS, ENOSYS);
VALUE(STARTUP_STACK_SIZE, sizeof(startup_stack));
VALUE(STACK_INITIAL_CALL_CONVENTION_USAGE, STACK_INITIAL_CALL_CONVENTION_USAGE);
VALUE(TIMER_LOAD, offsetof(struct qtime_entry, timer_load));
VALUE(XFER_SRC_FAULT, XFER_SRC_FAULT);
VALUE(XFER_DST_FAULT, XFER_DST_FAULT);
VALUE(XFER_SRC_CHECK, XFER_SRC_CHECK);
VALUE(XFER_DST_CHECK, XFER_DST_CHECK);
VALUE(ERRNO_EFAULT, EFAULT);
VALUE(SIGCODE_USER, SIGCODE_USER);
VALUE(SIGCODE_INTR, SIGCODE_INTR);
VALUE(SIGCODE_KERNEL, SIGCODE_KERNEL);
VALUE(SIGCODE_INXFER, SIGCODE_INXFER);
VALUE(SIGCODE_KEREXIT, SIGCODE_KEREXIT);
VALUE(SIGCODE_FATAL, SIGCODE_FATAL);
VALUE(SIGCODE_STORE, SIGCODE_STORE);
VALUE(SIGCODE_SSTEP, SIGCODE_SSTEP);
VALUE(SIGCODE_BDSLOT, SIGCODE_BDSLOT);
VALUE(AP_INTREVENT_FROM_IO_FLAG, AP_INTREVENT_FROM_IO_FLAG);
VALUE(SIGSEGV, SIGSEGV);
VALUE(SEGV_MAPERR, SEGV_MAPERR);
VALUE(SEGV_ACCERR, SEGV_ACCERR);
VALUE(SEGV_STKERR, SEGV_STKERR);
VALUE(SEGV_GPERR, SEGV_GPERR);
VALUE(SIGFPE, SIGFPE);
VALUE(FPE_INTDIV, FPE_INTDIV);
VALUE(FPE_INTOVF, FPE_INTOVF);
VALUE(FPE_FLTDIV, FPE_FLTDIV);
VALUE(FPE_FLTOVF, FPE_FLTOVF);
VALUE(FPE_FLTUND, FPE_FLTUND);
VALUE(FPE_FLTINV, FPE_FLTINV);
VALUE(FPE_FLTRES, FPE_FLTRES);
VALUE(FPE_NOFPU, FPE_NOFPU);
VALUE(SIGILL, SIGILL);
VALUE(ILL_ILLOPC, ILL_ILLOPC);
VALUE(ILL_COPROC, ILL_COPROC);
VALUE(ILL_PRVOPC, ILL_PRVOPC);
VALUE(SIGBUS, SIGBUS);
VALUE(BUS_ADRALN, BUS_ADRALN);
VALUE(BUS_OBJERR, BUS_OBJERR);
VALUE(SIGTRAP, SIGTRAP);
VALUE(TRAP_BRKPT, TRAP_BRKPT);
VALUE(TRAP_TRACE, TRAP_TRACE);
VALUE(FLTILL, FLTILL);
VALUE(FLTPRIV, FLTPRIV);
VALUE(FLTBPT, FLTBPT);
VALUE(FLTTRACE, FLTTRACE);
VALUE(FLTACCESS, FLTACCESS);
VALUE(FLTBOUNDS, FLTBOUNDS);
VALUE(FLTIOVF, FLTIOVF);
VALUE(FLTIZDIV, FLTIZDIV);
VALUE(FLTFPE, FLTFPE);
VALUE(FLTSTACK, FLTSTACK);
VALUE(FLTPAGE, FLTPAGE);

VALUE(FPUDATA_BUSY, FPUDATA_BUSY);
VALUE(FPUDATA_CPUMASK, FPUDATA_CPUMASK);
VALUE(FPUDATA_MASK, FPUDATA_MASK);


COMMENT("struct sigevent");
VALUE(SIGEV_COID, offsetof(struct sigevent, sigev_coid));
VALUE(SIGEV_ID, offsetof(struct sigevent, sigev_id));
VALUE(SIGEV_NOTIFY, offsetof(struct sigevent, sigev_notify));
VALUE(SIGEV_VALUE, offsetof(struct sigevent, sigev_value));
VALUE(SIGEV_CODE, offsetof(struct sigevent, sigev_code));
VALUE(SIGEV_PRIORITY, offsetof(struct sigevent, sigev_priority));

VALUE(__KER_MSG_RECEIVEV, __KER_MSG_RECEIVEV);
VALUE(__KER_MSG_READV, __KER_MSG_READV);
VALUE(__KER_NOP, __KER_NOP);
VALUE(__KER_BAD, __KER_BAD);
VALUE(__KER_SIGNAL_FAULT, __KER_SIGNAL_FAULT);
VALUE(QRV_NOIOV, QRV_NOIOV);
VALUE(INKERNEL_NOW, INKERNEL_NOW);
VALUE(INKERNEL_LOCK, INKERNEL_LOCK);
VALUE(INKERNEL_EXIT, INKERNEL_EXIT);
VALUE(INKERNEL_SPECRET, INKERNEL_SPECRET);
VALUE(INKERNEL_INTRMASK, INKERNEL_INTRMASK);

COMMENT("struct cpupage_entry");
VALUE(CPUPAGE_TLS, offsetof(struct cpupage_entry, tls));
VALUE(CPUPAGE_PLS, offsetof(struct cpupage_entry, pls));
VALUE(CPUPAGE_CPU, offsetof(struct cpupage_entry, cpu));
VALUE(CPUPAGE_SYSPAGE, offsetof(struct cpupage_entry, syspage));
VALUE(CPUPAGE_STATE, offsetof(struct cpupage_entry, state));
VALUE(CPUPAGE_SIZEOF, sizeof(struct cpupage_entry));

VALUE(PERFREGS_ENABLED_FLAG, PERFREGS_ENABLED_FLAG);
//
// CPU specific defines.... Have to change the COMMENT macro definition
//  so that we don't get overlapping variables.
//
#undef COMMENT
#define COMMENT( comm ) char NAME( comment, __LINE__, __ )[] = comm
//Can delete above two lines and uncomment following two once the
//new mkasmoff.h has made it's way through the system - bstecher
//#undef COMMENT_SUFFIX
//#define COMMENT_SUFFIX __
#include "cpu_asmoff.h"
