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
#include <sys/cpio.h>
#include <sys/storage.h>
#include <cpu_inline.h>
#include <unistd.h>

#include "modpkg_elf.h"

/* Modpkg (CPIO initrd) base and size, populated during init */
const uint8_t *modpkg_base;
size_t modpkg_size;

char *strdup(const char *s)
{
    size_t len = strlen(s) + 1;
    char *d = _smalloc(len);
    if (d)
        memcpy(d, s, len);
    return d;
}

static void modpkg_list_cb(const cpio_file_info_t *info, void *data)
{
    (void)data;
    if (info->filesize == 0)
        return;
    LOGF_D("  modpkg: %s (%u bytes)\n", info->filename, info->filesize);
}

static int modpkg_find_ramdisk(struct asinfo_entry *as, char *name, void *data)
{
    (void)name;
    (void)data;
    modpkg_base = (const uint8_t *)PHYS_TO_PTR(as->start);
    modpkg_size = (size_t)(as->end - as->start + 1);
    return 0; /* stop after first match */
}

static void modpkg_init(void)
{
    LOGF_D("kernel_init: modpkg_init\n");

    /* Find the ramdisk asinfo entry populated by startup */
    walk_asinfo("ramdisk", modpkg_find_ramdisk, NULL);

    if (modpkg_base == NULL || modpkg_size == 0) {
        kprintf("FATAL: modpkg not found (no initrd/ramdisk passed to kernel)\n");
        crash();
    }

    if (!cpio_check_valid(modpkg_base, modpkg_size)) {
        kprintf("FATAL: modpkg at %p is not a valid CPIO archive\n", modpkg_base);
        crash();
    }

    LOGF_D("modpkg: valid CPIO at %p, %lu bytes\n",
           modpkg_base, (unsigned long)modpkg_size);
    cpio_iterate(modpkg_base, modpkg_size, modpkg_list_cb, NULL);

    /* Parse ELF modules and load executables */
    modpkg_load_modules(modpkg_base, modpkg_size);
}

void kernel_init(int argc, char *argv[], char *env[])
{
    int i;
    ulong_t n;

    extern int cpunum_ready;

    /*
     * boot_cpunum, hart_ids[], and sscratch are already set by
     * syspage_init in kernel_entry.c.
     */
    cpunum_ready = 1;

    /*
     * Set inkernel flag so the allocator uses ker_free_list (not proc_free_list).
     * Without this, am_inkernel() returns false and _sreallocfunc() tries to
     * use mutex_lock and the proc free list, which is wrong during boot.
     */
    set_inkernel_init(INKERNEL_NOW | (get_cpunum() << 24));

    LOGF_D("kernel_init: entered\n");

    if (SYSPAGE_ENTRY(system_private)->private_flags & SYSTEM_PRIVATE_FLAG_EALREADY_NEW) {
        __ealready_value = EALREADY_NEW;
    } else {
        __ealready_value = EALREADY_OLD;
    }

    init_memmgr();
    init_traps();
    emm_init_mem(0);
    LOGF_D("kernel_init: heap_init(%lu)\n", (unsigned long)kopt.heap_pregrow);
    heap_init(kopt.heap_pregrow);
    LOGF_D("kernel_init: thread_init\n");
    thread_init();
    LOGF_D("kernel_init: init_objects\n");
    init_objects();

    /*
     * Switch tp from the early boot TLS to the idle thread's real TLS.
     * Store cpupage pointer in TLS.__reserved2[0] so get_cpunum()
     * continues to work.  Also update cpupage->tls for user-visible access.
     */
    {
        unsigned cpu = get_cpunum();
        struct _thread_local_storage *real_tls = get_active_thread(cpu)->un.lcl.tls;
        real_tls->__reserved2[0] = cpupageptr[cpu];
        cpupageptr[cpu]->tls = real_tls;
        w_tp((uint64_t)real_tls);
    }

    modpkg_init();
    LOGF_D("kernel_init: intrevent_init\n");
    intrevent_init(0);
    LOGF_D("kernel_init: timer_init\n");
    timer_init();
    LOGF_D("kernel_init: interrupt_init\n");
    interrupt_init();
    LOGF_D("kernel_init: init_cpu\n");
    init_cpu();

    /* Initialize PLIC: set all priorities and per-hart thresholds.
     * Must be after init_cpu() which sets up the interrupt tables. */
    {
        extern void plic_init(void);
        extern void plic_inithart(void);
        plic_init();
        plic_inithart();
    }

    // Remaining arguments are for taskman, save them in malloc'd storage
    argc -= (optind - 1);
    argv += (optind - 1);
    _argv = _smalloc(((unsigned)argc + 1) * sizeof(*argv));
    for (i = 1; i < argc; ++i) {
        _argv[i] = strdup(argv[i]);
    }
    _argv[0] = strdup(argv[1 - optind]);
    _argv[i] = NULL;
    _argc = argc;
    for (n = 0; env[n] != NULL; ++n) {
        //nothing to do
    }
    environ = _smalloc((n + 1) * sizeof(*environ));
    for (i = 0; i < n; ++i) {
        environ[i] = strdup(env[i]);
    }
    environ[i] = NULL;
    optind = -1;

    /*
     * If '-T' was given, arm the tracelogger now — every kernel event
     * from here on will land in the ring buffer, and a crash will dump
     * it via tr_dump_to_console().
     */
    if (kopt.auto_trace) {
        extern void tr_autostart(void);
        tr_autostart();
    }

    // This will return through the kernel and idle will be running!

    LOGF_D("kernel_init: ker_start\n");
    set_inkernel_init(0);
    ker_start();
}
