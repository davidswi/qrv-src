/*
 * printf_test — exercise libc printf/snprintf for known formatting bugs.
 *
 * Targets:
 *   - %#lx / %#x with ALT-flag prefix when followed by another conversion
 *     (the second conversion's iter-top reset of `ox[1]` was clobbering
 *     pending iov entries pointing at it, emitting NUL bytes mid-string).
 *   - Negative %d when followed by another conversion (same class of bug
 *     with the `sign` local).
 *
 * SPDX-License-Identifier: Apache-2.0
 * Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
 */

#include <stdio.h>
#include <string.h>
#include "test.h"

static void
expect(const char *name, const char *got, const char *want)
{
    char detail[256];
    if (strcmp(got, want) == 0) {
        test_ok(name);
        return;
    }
    snprintf(detail, sizeof detail,
             "got=[%s] want=[%s]", got, want);
    test_fail(name, detail);
}

void
test_printf(void)
{
    char buf[128];

    /* Single %#lx with no following conversion — was already correct. */
    snprintf(buf, sizeof buf, "%#lx", 0xe00000000UL);
    expect("single %#lx", buf, "0xe00000000");

    /* Two %#lx separated by literal — second one used to lose its 'x'. */
    snprintf(buf, sizeof buf, "%#lx/%#lx", 0xe00000000UL, 0x80000000UL);
    expect("two %#lx separated", buf, "0xe00000000/0x80000000");

    /* %#lx followed by %u — the %u iter resets ox[1] before flush. */
    snprintf(buf, sizeof buf, "DBI %#lx PLIC IRQ %u", 0x80000000UL, 56u);
    expect("%#lx then %u", buf, "DBI 0x80000000 PLIC IRQ 56");

    /* %#x with int arg, then trailing literal text. */
    snprintf(buf, sizeof buf, "X%#xY", 0x80000000u);
    expect("%#x then literal", buf, "X0x80000000Y");

    /* %#x followed by %u (the dropped-x case from /tmp/u740_5.log). */
    snprintf(buf, sizeof buf, "len=%#x irq=%u", 0x80000000u, 56u);
    expect("%#x then %u", buf, "len=0x80000000 irq=56");

    /* %X uppercase with same pattern. */
    snprintf(buf, sizeof buf, "v=%#X next=%d", 0xCAFEu, 7);
    expect("%#X then %d", buf, "v=0XCAFE next=7");

    /* %p followed by %u — pointer also uses the ox prefix.
       Default precision for %p is 2*sizeof(void*) = 16 hex digits. */
    snprintf(buf, sizeof buf, "p=%p n=%u", (void *)0xdeadbeefUL, 1u);
    expect("%p then %u", buf, "p=0x00000000deadbeef n=1");

    /* Negative %d followed by %d — sign-byte aliasing. */
    snprintf(buf, sizeof buf, "a=%d b=%d", -5, 100);
    expect("%d(neg) then %d", buf, "a=-5 b=100");

    /* Three conversions, varying types. */
    snprintf(buf, sizeof buf, "%#lx-%d-%s", 0xff00UL, -1, "end");
    expect("%#lx-%d-%s", buf, "0xff00--1-end");

    /* Width + ZEROPAD + ALT — must still get "0x" + zeroes + digits. */
    snprintf(buf, sizeof buf, "%#08x", 0xffu);
    expect("%#08x zeropad", buf, "0x0000ff");

    /* Width without ZEROPAD: spaces before the "0x" prefix. */
    snprintf(buf, sizeof buf, "[%8x]", 0xffu);
    expect("%8x space pad", buf, "[      ff]");

    /* Left-justify with ALT. */
    snprintf(buf, sizeof buf, "[%-#8x]", 0xffu);
    expect("%-#8x ladjust", buf, "[0xff    ]");

    /* Precision + ALT (zero pad between "0x" and digits). */
    snprintf(buf, sizeof buf, "%#.6x", 0xffu);
    expect("%#.6x precision", buf, "0x0000ff");
}
