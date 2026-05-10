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



/**
 * \file arch/x86/kern_def.h
 *
 * Various machine-specific kernel definitions.
 */

#ifndef __NEUTRINO_H_INCLUDED
#error x86/neutrino.h should not be included directly.
#endif

#define CLOCKCYCLES_INCR_BIT	0

#if defined(__GNUC__) || defined(__INTEL_COMPILER)
#define ClockCycles()	({ register _Uint64t __cycles; __asm__ __volatile__( \
						"rdtsc" \
						: "=A" (__cycles)); __cycles; })

#define __inline_InterruptDisable() __asm__ __volatile__ ( \
		"cli\n" \
		"\tmovl %%eax,%%eax" \
		: : :"memory")

#define __inline_InterruptEnable() __asm__ __volatile__ ( \
		"sti" \
		: : :"memory")

/*
 * Make sure gcc doesn't try to be clever and move things around
 * on us. We need to use _exactly_ the address the user gave us,
 * not some alias that contains the same information.
 */
#ifndef __atomic_fool_gcc
struct __gcc_fool { int __fool[100]; };
#define __atomic_fool_gcc(__x) (*(volatile struct __gcc_fool *)__x)
#endif

#define __inline_InterruptUnlock(__spin)	({ \
	extern unsigned __cpu_flags; \
	struct intrspin __attribute__((__unused__)) *__check = (__spin); \
	if(__cpu_flags & (1 << 15)) __asm__ __volatile__("mfence");	\
	__asm__ __volatile__ (	\
		"movl $0,%0\n\t"	\
		"sti"	\
		: : "m" (__atomic_fool_gcc(__spin)) :"memory"); })

#define __inline_InterruptLock(__spin)		({ \
	struct intrspin	__attribute__((__unused__)) *__check = (__spin); \
	register int	__tmp; \
	__asm__ __volatile__ ( \
		"cli\n" \
		"0:\n\t" \
		"movl $1,%0\n\t" \
		"xchgl %1,%0\n\t" \
		"testl %0,%0\n\t" \
		"jz 1f\n\t" \
		".byte 0xf3,0x90\n\t" \
		"jmp 0b\n\t" \
		"1:\n\t" \
		: "=&r" (__tmp) : "m" (__atomic_fool_gcc(__spin)) :"memory"); })

#define __inline_InterruptStatus()		({register _Uint32t __flags; __asm__ __volatile__ ( \
						"pushfl\n\t" \
						"pop %0\n\t" \
						: "=r" (__flags) : : "memory"); __flags & 0x200; })

#define __inline_DebugBreak()	((void)({ __asm__ __volatile__ ("int $0x03": :); }))

#define __inline_DebugKDBreak()	((void)({ __asm__ __volatile__ ("int $0x20": :); }))

#define __inline_DebugKDOutput(__text, __len) ((void)({ \
	__asm__ __volatile__ ( \
		"int $0x21" \
		: :"a" (__text), "d" (__len));	}))

#else
#error Compiler not defined.
#endif
