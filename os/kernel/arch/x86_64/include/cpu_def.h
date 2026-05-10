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

#include <x86/v86.h>
#include <x86/cpu.h>
#include <x86/inline.h>
#include <x86/priv.h>
#include <x86/smpxchg.h>

#define FAULT_ISWRITE(_n)	((_n) & X86_FAULT_WRITE)

typedef X86_CPU_REGISTERS	CPU_REGISTERS;
typedef X86_FPU_REGISTERS	FPU_REGISTERS;
typedef X86_ALT_REGISTERS	ALT_REGISTERS;
typedef X86_PERFREGS		PERF_REGISTERS;
#define CPU_STRINGNAME		X86_STRINGNAME

#define STARTUP_STACK_NBYTES		4096 //	increase for -O0 kdeb build 2048
#define KER_STACK_NBYTES			8192
#define IDLE_STACK_NBYTES			256
#define DEF_MAX_THREAD_STACKSIZE	4096

#define DEF_VIRTUAL_THREAD_STACKSIZE		131072
#define DEF_PHYSICAL_THREAD_STACKSIZE		4096
#define DEF_VIRTUAL_FIRST_THREAD_STACKSIZE	524288
#define DEF_PHYSICAL_FIRST_THREAD_STACKSIZE	4096

#define STACK_ALIGNMENT						4
#define STACK_INITIAL_CALL_CONVENTION_USAGE	0

#define CPU_P2V(p)				((uintptr_t)(p))
#define CPU_P2V_NOCACHE(p)		CPU_P2V(p)
#define CPU_V2P(v)				((paddr_t)(uintptr_t)(v))
#define CPU_VADDR_IN_RANGE(v)	1

#define VM_USER_SPACE_BOUNDARY		0xbfffffff
#define VM_KERN_SPACE_BOUNDARY		0xffffffff

#define PERFREGS_CPUID_X86	0x0001
#define PERFREGS_PARTID_PENTIUM		0x0001
#define PERFREGS_PARTID_P6FAMILY	0x0002
#define PERFREGS_PARTID_PENTIUM4XEON	0x0004

/* registers that need to be saved for interrupt routine invocation */
struct cpu_intrsave {
	char	dummy;
};

/* Breakpoint fields that this cpu may need for breakpoints */
#define CPU_DEBUG_BRKPT		\
	int				hwreg;	\
	uint8_t			old[4];

/* Fields this cpu may need for debugging a process */
#undef CPU_DEBUG

/* CPU specific fields in the thread entry structure */
struct cpu_thread_entry {
	X86_PERFREGS	*pcr;
	//nmi_overflow must be last thing in structure
	uint32_t		nmi_overflow[3];
};

/* cpu specific information for memmgr fault handling */
struct cpu_fault_info {
	unsigned	code;
};

/* Extra state (read only) made available by the kernel debugger */
struct cpu_extra_state {
	uint32_t		cr[5];
};


void	v86_mark_running(unsigned on);

