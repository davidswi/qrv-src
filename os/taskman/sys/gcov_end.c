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

static unsigned *force_cc1_to_data[] __attribute__((unused)) = { 0 };

asm(".section .ctors,\"aw\"");
unsigned _ctors_end[] = { 0 };

asm(".previous");

extern unsigned _ctors_begin;

void gcov_init(void)
{
    void (*func)(void);
    unsigned *p;

    for (p = &_ctors_end[0] - 1; p > &_ctors_begin; p--) {
        func = (void *) *p;
        func();
    }
}

#ifdef __X86__
void _init(void)
{
}
#endif
