/*
 * SPDX-License-Identifier: QNX-QCL-2.0
 * Copyright 2007, QNX Software Systems. All Rights Reserved.
 */

#if defined(__X86_64__)

	#include <sys/syspage.h>

	#define in_interrupt()		0  /* NYI */

	static __inline__ struct _thread_local_storage * __attribute__((__unused__,__const__)) LIBC_TLS(void) {
		register struct _thread_local_storage *__p;
		__asm__ ("movq %%fs:0, %0" : "=r" (__p) :);
		return __p;
	}

	#define CONDITION_CYCLES(c)		((unsigned long)(c))

	#define L2V_CHEAT

#elif defined(__RISCV__)

	#include <sys/syspage.h>

	#define in_interrupt()		0  /* NYI */

	static __inline__ struct _thread_local_storage * __attribute__((__unused__,__const__)) LIBC_TLS(void) {
		void *__tls;
		__asm__ ("mv %0, tp" : "=r" (__tls));
		return (struct _thread_local_storage *)__tls;
	}

	#define CONDITION_CYCLES(c)		((unsigned long)(c))

	#define L2V_CHEAT

#else

	#error not configured for system

#endif
