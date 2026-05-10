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

#include <cpu_x86.h>

int  xfer_setjmp(jmp_buf env);
void xfer_longjmp(jmp_buf env, int val, CPU_REGISTERS *regs);

#define REGIP(reg)			((reg)->eip)
#define REGSP(reg)			((reg)->esp)
#define REGSTATUS(reg)		((reg)->eax)
#define REGTYPE(reg)		((reg)->eax)

#define SETREGIP(reg,v)			(REGIP(reg) = (uint32_t)(v))
#define SETREGSP(reg,v)			(REGSP(reg) = (uint32_t)(v))
#define SETREGSTATUS(reg,v)		(REGSTATUS(reg) = (uint32_t)(v))
#define SETREGTYPE(reg,v)       (REGTYPE(reg) = (uint32_t)(v))

#define KER_ENTRY_SIZE		2	/* size of kernel entry opcode */
#define KERERR_SKIPAHEAD	1	/* increment IP by this much on error */

extern unsigned volatile inkernel;

#define CONFIG_COUNT_CYCLES(count, cycles) *(cycles) += (count);

#define CPU_RD_SYSADDR_OK(thp, p, size)	within_syspage((uintptr_t)(p), (size))

void set_trap(unsigned, void (*)());

#pragma pack(push, 1)
struct segment_info {
	uint16_t	limit;
	uint32_t	base;
};
#pragma pack(pop)

#if (defined(__GNUC__) || defined(__ICC))

#define rd_probe_1(ptr)	({ __attribute__((unused)) uint32_t dummy = *(const volatile uint32_t *)(ptr); })

#define rd_probe_num(ptr, num)	({ \
			unsigned tmp; \
			__asm__ __volatile__( \
			"rep; lodsl" \
			: "=S" (tmp), "=c" (tmp) : "S" ((const void *)(ptr)), "c" (num) : "eax"); })

#define wr_probe_1(ptr)	({ asm volatile( "add $0,(%0)" : : "r" (ptr)); })

#define wr_probe_num(ptr, num)	({ \
			unsigned tmp; \
			__asm__ __volatile__( \
			"rep; movsl" \
			: "=D" (tmp), "=S" (tmp), "=c" (tmp) : "D" ((ptr)), "S" ((ptr)), "c" (num) :  "eax"); })

#define _mypriv()	({ register unsigned priv; __asm__( \
					"movw %%cs,%w0\n\tandl $3,%0": "=r" (priv)); priv; })

#define __inline_xfer_memcpy(dst, src, n) ({ 			\
	int	d0, d1, d2;					\
	__asm__ __volatile__ (					\
		"movl	%%ecx,%%eax\n"				\
		"shr	$2,%%ecx\n"				\
		"repne;	movsl\n"				\
		"movl	%%eax,%%ecx\n"				\
		"andl	$3,%%ecx\n"				\
		"jz		1f\n"				\
		"repne;	movsb\n"				\
		"1: \n"						\
		:"=&c" (d0), "=&D" (d1), "=&S" (d2)		\
		:"0" (n), "1" ((long) dst), "2" ((long) src)	\
		:"eax", "memory");	})

#else

#error Compiler not defined.

#endif

#define am_inkernel()			(_mypriv() == 0)

#if CONFIG_PROCESSORS_MAX > 1
	#if defined(__GNUC__)
		#define bitset_inkernel(bits)	({ __asm__ __volatile__("lock; orl %0,inkernel": : "i" (bits) :"memory"); })
		#define bitclr_inkernel(bits)	({ __asm__ __volatile__("lock; andl %0,inkernel": : "i" (~(bits)) :"memory"); })
	#else
		#error Compiler not defined
	#endif
	#define atomic_set(m, v)		smp_locked_or(m, v)
	#define atomic_clr(m, v)		smp_locked_and(m, ~(v))
	#define HAVE_INKERNEL_STORAGE	1
	#define INKERNEL_BITS_SHIFT	8
#else
	#define atomic_set(m, v)	(*(m) |= (v))
	#define atomic_clr(m, v)	(*(m) &= ~(v))
#endif

//
// This is never written into eflags, it's just in the copy
// of eflags that we save in a thread's register context.
//
#define	SYSENTER_EFLAGS_BIT		_ONEBIT32L( 31 )

#define GOT_HERE(c,l)	(*(volatile char *)(realmode_addr + (0xb8000+(160*(l))) + get_cpunum()*2) = (c))

/* 
