/*-
 * SPDX-License-Identifier: BSD-3-Clause
 *
 * Copyright (c) 1991, 1993
 *	The Regents of the University of California.  All rights reserved.
 *
 * Derived from FreeBSD sys/cdefs.h.
 * Simplified for QRV OS: GCC >= 10 only, C11+, ELF.
 */

#ifndef _SYS_CDEFS_H_
#define _SYS_CDEFS_H_

#include <sys/features.h>
#include <stddef.h>

/*
 * Testing against Clang-specific extensions.
 */
#ifndef __has_attribute
#define __has_attribute(x)  0
#endif
#ifndef __has_extension
#define __has_extension     __has_feature
#endif
#ifndef __has_feature
#define __has_feature(x)    0
#endif
#ifndef __has_include
#define __has_include(x)    0
#endif
#ifndef __has_builtin
#define __has_builtin(x)    0
#endif

/*
 * C++ name mangling guards.
 */
#if defined(__cplusplus)
#define __BEGIN_DECLS   extern "C" {
#define __END_DECLS     }
#else
#define __BEGIN_DECLS
#define __END_DECLS
#endif

/*
 * Compiler feature detection.  GCC >= 10 supports all of these,
 * so they are unconditionally defined.
 */
#define __GNUCLIKE_ASM                  3
#define __GNUCLIKE___TYPEOF             1
#define __GNUCLIKE___OFFSETOF           1
#define __GNUCLIKE___SECTION            1
#define __GNUCLIKE_CTOR_SECTION_HANDLING 1
#define __GNUCLIKE_BUILTIN_CONSTANT_P   1
#define __GNUCLIKE_BUILTIN_VARARGS      1
#define __GNUCLIKE_BUILTIN_STDARG       1
#define __GNUCLIKE_BUILTIN_VAALIST      1
#define __GNUCLIKE_BUILTIN_NEXT_ARG     1
#define __GNUCLIKE_BUILTIN_MEMCPY       1
#define __GNUCLIKE_MATH_BUILTIN_RELOPS
#define __GNUCLIKE_MATH_BUILTIN_CONSTANTS
#define __GNUC_VA_LIST_COMPATIBILITY    1
#define __CC_SUPPORTS_INLINE            1
#define __CC_SUPPORTS___INLINE          1
#define __CC_SUPPORTS___INLINE__        1
#define __CC_SUPPORTS___FUNC__          1
#define __CC_SUPPORTS_WARNING           1
#define __CC_SUPPORTS_VARADIC_XXX       1
#define __CC_SUPPORTS_DYNAMIC_ARRAY_INIT 1

/*
 * Compiler memory barrier.
 */
#define __compiler_membar() __asm __volatile(" " : : : "memory")

/*
 * Token pasting and stringification.
 */
#define __P(protos)     protos
#define __CONCAT1(x,y)  x ## y
#define __CONCAT(x,y)   __CONCAT1(x,y)
#define __STRING(x)     #x
#define __XSTRING(x)    __STRING(x)

/*
 * Legacy K&R compat — all resolve to their ANSI equivalents.
 */
#define __const     const
#define __signed    signed
#define __volatile  volatile
#if !defined(__cplusplus)
#define __inline    inline
#endif

/*
 * Function and variable attributes.
 */
#define __dead2             __attribute__((__noreturn__))
#define __pure2             __attribute__((__const__))
#define __unused            __attribute__((__unused__))
#define __used              __attribute__((__used__))
#define __packed            __attribute__((__packed__))
#define __aligned(x)        __attribute__((__aligned__(x)))
#define __section(x)        __attribute__((__section__(x)))
#define __alloc_size(x)     __attribute__((__alloc_size__(x)))
#define __alloc_size2(n, x) __attribute__((__alloc_size__(n, x)))
#define __alloc_align(x)    __attribute__((__alloc_align__(x)))
#define __malloc_like       __attribute__((__malloc__))
#define __pure              __attribute__((__pure__))
#define __always_inline     __inline__ __attribute__((__always_inline__))
#define __noinline          __attribute__((__noinline__))
#define __nonnull(x)        __attribute__((__nonnull__ x))
#define __nonnull_all       __attribute__((__nonnull__))
#define __fastcall          __attribute__((__fastcall__))
#define __result_use_check  __attribute__((__warn_unused_result__))
#define __returns_twice     __attribute__((__returns_twice__))
#define __unreachable()     __builtin_unreachable()
#define __weak_symbol       __attribute__((__weak__))
#define __null_sentinel     __attribute__((__sentinel__))
#define __exported          __attribute__((__visibility__("default")))
#define __hidden            __attribute__((__visibility__("hidden")))

/*
 * Branch prediction hints.
 */
#define __predict_true(exp)     __builtin_expect((exp), 1)
#define __predict_false(exp)    __builtin_expect((exp), 0)

/*
 * C99 restrict qualifier.
 */
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 199901
#define __restrict
#else
#define __restrict  restrict
#endif

/*
 * C99 static array indices in function parameter declarations.
 */
#if !defined(__cplusplus) && \
    (defined(__clang__) || __GNUC_PREREQ__(4, 6)) && \
    (!defined(__STDC_VERSION__) || (__STDC_VERSION__ >= 199901))
#define __min_size(x)   static (x)
#else
#define __min_size(x)   (x)
#endif

/*
 * C11 keyword support.  GCC >= 10 supports all of these natively
 * when compiling as C11 or later, so these are mostly no-ops.
 */
#if !defined(__STDC_VERSION__) || __STDC_VERSION__ < 201112L
#define _Alignas(x)     __aligned(x)
#define _Alignof(x)     __alignof(x)
#define _Noreturn        __dead2
#define _Thread_local    __thread
#if !defined(__cplusplus)
#define _Atomic(T)       struct { T volatile __val; }
#endif
#endif

/*
 * _Generic() support.
 */
#if (defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L) || \
    __has_extension(c_generic_selections)
#define __generic(expr, t, yes, no) _Generic(expr, t: yes, default: no)
#elif __GNUC_PREREQ__(3, 1) && !defined(__cplusplus)
#define __generic(expr, t, yes, no) \
    __builtin_choose_expr( \
        __builtin_types_compatible_p(__typeof(expr), t), yes, no)
#endif

/*
 * printf/scanf format checking.
 */
#define __printflike(fmtarg, firstvararg) \
        __attribute__((__format__(__printf__, fmtarg, firstvararg)))
#define __scanflike(fmtarg, firstvararg) \
        __attribute__((__format__(__scanf__, fmtarg, firstvararg)))
#define __format_arg(fmtarg) \
        __attribute__((__format_arg__(fmtarg)))
#define __strfmonlike(fmtarg, firstvararg) \
        __attribute__((__format__(__strfmon__, fmtarg, firstvararg)))
#define __strftimelike(fmtarg, firstvararg) \
        __attribute__((__format__(__strftime__, fmtarg, firstvararg)))
#define __printf0like(fmtarg, firstvararg)

/*
 * ELF symbol references and versioning.
 */
#define __strong_reference(sym,aliassym) \
    extern __typeof (sym) aliassym __attribute__((__alias__(#sym)))
#define __weak_reference(sym,alias) \
    __asm__(".weak " #alias); \
    __asm__(".equ "  #alias ", " #sym)
#define __warn_references(sym,msg) \
    __asm__(".section .gnu.warning." #sym); \
    __asm__(".asciz \"" msg "\""); \
    __asm__(".previous")
#define __sym_compat(sym,impl,verid) \
    __asm__(".symver " #impl ", " #sym "@" #verid)
#define __sym_default(sym,impl,verid) \
    __asm__(".symver " #impl ", " #sym "@@" #verid)

/*
 * offsetof and containerof.
 */
#define __offsetof(type, field) offsetof(type, field)
#define __rangeof(type, start, end) \
    (__offsetof(type, end) - __offsetof(type, start))

#define __containerof(x, s, m) ({                   \
    const volatile __typeof(((s *)0)->m) *__x = (x);       \
    __DEQUALIFY(s *, (const volatile char *)__x - __offsetof(s, m));\
})

/*
 * Qualifier stripping casts.
 */
#define __DECONST(type, var)    ((type)(__UINTPTR_TYPE__)(const void *)(var))
#define __DEVOLATILE(type, var) ((type)(__UINTPTR_TYPE__)(volatile void *)(var))
#define __DEQUALIFY(type, var)  ((type)(__UINTPTR_TYPE__)(const volatile void *)(var))

/*
 * Clang nullability qualifiers (no-ops on GCC).
 */
#if !(defined(__clang__) && __has_feature(nullability))
#define _Nonnull
#define _Nullable
#define _Null_unspecified
#define __NULLABILITY_PRAGMA_PUSH
#define __NULLABILITY_PRAGMA_POP
#else
#define __NULLABILITY_PRAGMA_PUSH _Pragma("clang diagnostic push") \
    _Pragma("clang diagnostic ignored \"-Wnullability-completeness\"")
#define __NULLABILITY_PRAGMA_POP _Pragma("clang diagnostic pop")
#endif

/*
 * Clang thread safety annotations (no-ops on GCC).
 */
#if __has_extension(c_thread_safety_attributes)
#define __lock_annotate(x)  __attribute__((x))
#else
#define __lock_annotate(x)
#endif

#define __lockable              __lock_annotate(lockable)
#define __locks_exclusive(...)  __lock_annotate(exclusive_lock_function(__VA_ARGS__))
#define __locks_shared(...)     __lock_annotate(shared_lock_function(__VA_ARGS__))
#define __trylocks_exclusive(...) __lock_annotate(exclusive_trylock_function(__VA_ARGS__))
#define __trylocks_shared(...)  __lock_annotate(shared_trylock_function(__VA_ARGS__))
#define __unlocks(...)          __lock_annotate(unlock_function(__VA_ARGS__))
#define __asserts_exclusive(...) __lock_annotate(assert_exclusive_lock(__VA_ARGS__))
#define __asserts_shared(...)   __lock_annotate(assert_shared_lock(__VA_ARGS__))
#define __requires_exclusive(...) __lock_annotate(exclusive_locks_required(__VA_ARGS__))
#define __requires_shared(...)  __lock_annotate(shared_locks_required(__VA_ARGS__))
#define __requires_unlocked(...) __lock_annotate(locks_excluded(__VA_ARGS__))
#define __no_lock_analysis      __lock_annotate(no_thread_safety_analysis)
#define __guarded_by(x)         __lock_annotate(guarded_by(x))
#define __pt_guarded_by(x)      __lock_annotate(pt_guarded_by(x))

#define _STD_BEGIN
#define _STD_END

#endif /* _SYS_CDEFS_H_ */
