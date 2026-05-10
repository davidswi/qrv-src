/*
 * ker_init.c — Post-boot kernel initialization (taskman / test binary loading)
 *
 * License: Apache 2.0
 */

#include "externs.h"
#include "modpkg_elf.h"
#ifdef CONFIG_KERNEL_MODULE_LOADER
#include "kerlink.h"
#endif
#include <sys/storage.h>
#include <paging.h>
#include <cpu_inline.h>

typedef void (*qkx_entry_fn)(int argc, char **argv);

void ker_start_taskman(void)
{
    uintptr_t qkx_entry = 0;

    kprintf("\n*** QRV kernel: preparing to start taskman ***\n\n");

#ifdef CONFIG_KERNEL_MODULE_LOADER
    /* Load libc.qrl first (so .qkx can resolve against it) */
    {
        int i;
        for (i = 0; i < modpkg_nmodules; i++) {
            if (modpkg_modules[i].type != QRV_TYPE_SHLIB)
                continue;
            /* Only load libc.qrl for now; ld-qrv.so is for user-space */
            const char *bn = modpkg_modules[i].name;
            const char *p;
            for (p = bn; *p; p++) {
                if (*p == '/')
                    bn = p + 1;
            }
            if (strcmp(bn, "libc.qrl") != 0)
                continue;
            kerlink_load_shlib(
                (const void *)modpkg_modules[i].load_base,
                modpkg_modules[i].load_size,
                modpkg_modules[i].name);
        }
    }

    /* Select which .qkx to link */
    {
        const char *want = "taskman.qkx";
        const struct modpkg_module *qkx;
        int i;
        for (i = 0; i < modpkg_nmodules; i++) {
            qkx = &modpkg_modules[i];
            if (qkx->type != QRV_TYPE_QKX)
                continue;
            if (want != NULL) {
                /* Match against basename (skip path prefix) */
                const char *bn = qkx->name;
                const char *p;
                for (p = bn; *p; p++) {
                    if (*p == '/')
                        bn = p + 1;
                }
                if (strcmp(bn, want) != 0)
                    continue;
            }
            qkx_entry = kerlink_load_qkx((const void *)qkx->load_base,
                                           qkx->load_size, qkx->name);
        }
    }
#else
    /* No module loader — .qkx modules cannot be linked */
    {
        int i;
        for (i = 0; i < modpkg_nmodules; i++) {
            if (modpkg_modules[i].type == QRV_TYPE_QKX)
                crash_halt("%s is not a static executable\n"
                           "System halted.\n", modpkg_modules[i].name);
        }
    }
#endif

    /*
     * Store cpupage in this CPU's TLS.__reserved2[0] and update
     * cpupage->tls.  By this point, tp already holds the idle
     * thread's real TLS (set in kernel_init).
     */
    {
        unsigned cpu = get_cpunum();
        struct _thread_local_storage *tls;
        __asm__ volatile("mv %0, tp" : "=r"(tls));
        tls->__reserved2[0] = cpupageptr[cpu];
        cpupageptr[cpu]->tls = tls;
    }

    /* Call taskman's entry point */
    if (qkx_entry != 0)
        ((qkx_entry_fn)qkx_entry)(1, NULL);

    /*
     * User-space programs are spawned by bootimage_start() via the
     * normal spawn() path, which creates proper processes with address
     * spaces.  The boot thread returns to idle().
     */
}
