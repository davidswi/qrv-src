/*
 * QRV System Shell, based on mksh
 *
 * Compiler / language toolkit: compile-time assertions, flexible array
 * member helpers, stringification, predict-true/false, mbccABEND hook.
 *
 * Floor: C11 + <stdint.h>.  No MSVC, Watcom, klibc, dietlibc, NWCC,
 * C++, EBCDIC, or pre-C99 fallbacks.  This header only depends on
 * <stddef.h> for size_t / offsetof.
 *
 * mbccABEND must be defined by the user before #include here, since
 * we don't pull in <stdlib.h> for abort().
 *
 * Copyright (c) 19xx pdksh authors
 * Copyright (c) 2002-2025 Thorsten Glaser <tg@mirbsd.org>
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#ifndef SYSKERN_MBSDCC_H
#define SYSKERN_MBSDCC_H 1

#include <stddef.h>

#ifndef mbccABEND
#define mbccABEND(reasonstr) abort()
#endif

/* gcc branch-prediction hints (we always have gcc).  May already be
   provided by <sys/cdefs.h> or similar — guard accordingly. */
#ifndef __predict_true
#define __predict_true(exp)             __builtin_expect(!!(exp), 1)
#endif
#ifndef __predict_false
#define __predict_false(exp)            __builtin_expect(!!(exp), 0)
#endif

/* mbsdint.h replaces this with mbiSIZE_MAX once SIZE_MAX is in scope */
#undef mbccSIZE_MAX
#define mbccSIZE_MAX                    ((size_t)~(size_t)0)

#define mbcextern                       extern
#define mbcextern_beg                   /* nothing */
#define mbcextern_end                   /* nothing */

/* compiler-warning pragma stubs (kept as no-ops for callers) */
#define mbmscWd(d)                      /* nothing */
#define mbmscWs(d)                      /* nothing */
#define mbmscWpop                       /* nothing */

/* in-expression compile-time check evaluating to 0 */
#define mbccChkExpr(test)                                                                  \
    (sizeof(struct { unsigned int(mbccChkExpr) : ((0 + (test)) ? 1 : -1); }) * 0)

/* ensure value x is a constant expression (and pass it through) */
#define mbccCEX(x)                                                                         \
    (sizeof(struct { unsigned int(mbccCEX) : (((0 + (x)) && 1) + 1); }) * 0 + (x))

/* flexible array member — C99/C11 mandates the empty-bracket form */
#define mbccFAMslot(type, memb)         type memb[]
#define mbccFAMsz_i(t, memb, sz)        ((size_t)(offsetof(t, memb) + (size_t)sz))

/* compile-time-constant FAM size */
#define mbccFAMSZ(struc, memb, sz)                                                         \
    ((size_t)(mbccChkExpr(mbccSIZE_MAX - sizeof(struc) > mbccCEX((size_t)(sz))) +          \
              (mbccFAMsz_i(struc, memb, (sz)) > sizeof(struc) ? mbccFAMsz_i(struc, memb,   \
                                                                           (sz))           \
                                                              : sizeof(struc))))
/* run-time FAM size */
#define mbccFAMsz(struc, memb, sz)                                                         \
    ((size_t)(!(mbccSIZE_MAX - sizeof(struc) > (size_t)(sz))                               \
                  ? (mbccABEND("mbccFAMsz: " mbccS(sz) " too large for " mbccS(struc) "."  \
                               mbccS(memb)),                                               \
                     0)                                                                    \
                  : (mbccFAMsz_i(struc, memb, (sz)) > sizeof(struc)                        \
                         ? mbccFAMsz_i(struc, memb, (sz))                                  \
                         : sizeof(struc))))

/* example:
 *
 * struct s {
 *  int type;
 *  mbccFAMslot(char, label);   // like char label[…];
 * };
 * struct s *sp = malloc(mbccFAMsz(struct s, label, strlen(labelvar) + 1U));
 * struct s *np = malloc(mbccFAMSZ(struct s, label, sizeof("myname")));
 * memcpy(np->label, "myname", sizeof("myname"));
 */

/* sizeof a struct field */
#define mbccFSZ(struc, memb)            (sizeof(((struc){0}).memb))

/* stringification with expansion */
#define mbccS(x)                        #x
#define mbccS2(x)                       mbccS(x)

/* compile-time assertion — C11 _Static_assert is the only path */
#define mbccCTA(fldn, cond)             _Static_assert(cond, mbccS(fldn))

/* assertion block (a CTA carrier struct, just for grouping/scoping) */
#define mbCTA_BEG(name)                                                                    \
    struct ctassert_##name {                                                               \
        char t[2];                                                                         \
    } /* semicolon provided by user */
#define mbCTA_END(name)                                                                    \
    struct ctassert2##name {                                                               \
        char t[sizeof(struct ctassert_##name) > 1U ? 1 : -1];                              \
    } /* semicolon provided by user */

/* single assertion */
#define mbCTA(name, cond)               mbccCTA(cta_##name, (cond))

/* nil pointer constant */
#define mbnil                           ((void *)0)

/* prefix to suppress -Wunused-result when truly nothing can be done */
#define SHIKATANAI                      (void)

#endif /* !SYSKERN_MBSDCC_H */
