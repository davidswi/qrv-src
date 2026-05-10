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

/* All exceptions are now disabled by default (incidentally
   all exceptions disabled is the default state instilled
   by the fninit call) to maintain compatability across
   hw platforms and emulators.

#define init_fpu_state()	\
	{						\
		short	cw;			\
							\
		asm volatile(		\
			"fninit		;"	\
			"fstcw	%0	;"	\
			"fwait"			\
			: "=m" (cw));	\
		cw &= 0xfff2;		\
		asm volatile(		\
			"fldcw	%0	;"	\
			"fwait"			\
			:				\
			: "m" (cw));	\
	}
*/
#define init_fpu_state()	\
	{						\
		asm volatile(		\
			"fninit; "		\
			"fwait   "		\
			: );			\
	}

void
fpusave_alloc() {
	tThread	*act = actives[get_cpunum()];

	if(act->fpudata) crash();

	// If no fpu then abort
	if((rdcr0() & X86_MSW_MP_BIT) == 0) {

		usr_fault(SIGFPE + (FPE_NOFPU*256) + (FLTNOFPU*65536), act, KIP(act));
		return;
	}

	// Save any active state
	InterruptDisable();
	if(actives_fpu[get_cpunum()] != NULL) {
		cpu_force_fpu_save(actives_fpu[get_cpunum()]);
		actives_fpu[get_cpunum()] = NULL;
	}
	InterruptEnable();

	// Clear task switched flag so we don't fault touching the FPU.
	clts();

	//Init FPU state and enable Invalid Op, Zero Div, Overflow exceptions.
	init_fpu_state();

	// Allocate a save area.
	if((act->fpudata = object_alloc(NULL, &fpu_souls)) == NULL) {
		usr_fault(SIGFPE + (FPE_NOMEM*256) + (FLTNOFPU*65536), act, KIP(act));
		return;
	}

	act->fpudata = (void *)((unsigned)act->fpudata | (get_cpunum() & FPUDATA_CPUMASK) | FPUDATA_BUSY);
	actives_fpu[get_cpunum()] = act;
}


const unsigned char fpuerr2code[6] ={
	FPE_FLTINV, FPE_FLTRES, FPE_FLTDIV,
	FPE_FLTOVF, FPE_FLTUND, FPE_FLTRES
};


