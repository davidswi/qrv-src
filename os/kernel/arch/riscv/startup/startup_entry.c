/**
 * \brief startup_entry() — first C function after reset (called from head.S)
 *
 * \license Apache 2.0 (http://www.apache.org/licenses/LICENSE-2.0)
 *
 * \copyright (c) 2008 QNX Software Systems.
 */

#include <startup.h>
#include <startup_proto.h>
#include <sys/storage.h>
#include <sbi.h>
#include <paging.h>
#include <options.h>

struct kernel_options kopt = KERNEL_OPTIONS_INIT;

unsigned paddr_bits;
unsigned long cycles_freq;
chip_info dbg_device[2];
unsigned patch_channel;

/*
 * These are shared with the kernel (kexterns.c defines them too).
 * Use 'extern' here to avoid duplicate symbol errors with -fno-common.
 * Startup's setup_cmdline() populates them; the kernel re-sets them later.
 */
extern char **_argv;
extern int _argc;
chip_info timer_chip;
unsigned (*timer_start)(void);
unsigned (*timer_diff)(unsigned start);

/*
 * _syspage_ptr is the global syspage pointer shared between startup and kernel.
 * The definition lives in kernel/kexterns.c (via KERDEFN); startup uses extern.
 */
extern struct syspage_entry *_syspage_ptr;

unsigned misc_flags;
bool secure_system = 0;

extern int hardware_init(int argc, char **argv, char **envv);
extern void kernel_entry(struct syspage_entry *sysp);
char boot_command_line[CONFIG_MAX_BOOTLINE_SIZE];
/*
 * Pristine copy of the boot command line.  setup_cmdline() splits
 * boot_command_line[] in place by replacing inter-token spaces with
 * NULs, so by the time the syspage is built we'd have lost the
 * space-separated form.  Save a copy first; ship it to the syspage
 * so /sys/cmdline can present it intact.
 */
char boot_command_line_orig[CONFIG_MAX_BOOTLINE_SIZE];

static char *argv[64];

#ifdef CONFIG_BOOT_ENV_VARS
static char *envv[64];
#else
static char **envv = NULL;
#endif


/**
 * \brief Initialize argc and argv variables from boot_command_line.
 */
static void setup_cmdline(void)
{
    char *s = boot_command_line;
    int i = 0, argc = 0;
    int n = (int)strlen(boot_command_line);

    /* Snapshot the pristine command line before destructive split. */
    memcpy(boot_command_line_orig, boot_command_line, (size_t)n + 1);

    while (i < n && argc < (int)NUM_ELTS(argv)) {
        /* Skip consecutive spaces */
        while (i < n && s[i] == ' ') i++;
        if (i >= n || s[i] == '\0')
            break;
        argv[argc++] = s + i;
        /* Find end of token (bounded by string length) */
        while (i < n && s[i] != ' ' && s[i] != '\0') i++;
        /* Null-terminate and advance past the space */
        if (i < n && s[i] == ' ')
            s[i++] = '\0';
    }
    argv[argc] = NULL;

#ifdef CONFIG_BOOT_ENV_VARS
    int envc = 0
    for (i = 0; i < boot_args.envc; ++i) {
        if (i < sizeof envv / sizeof *envv - 1)
            envv[envc++] = args;
        while (*args++);
    }
    envv[envc] = 0;
#endif
    _argc = argc;
    _argv = argv;
}

/**
 * \brief startup_entry() — first C function in supervisor mode, called from head.S.
 *
 * Initializes the board, parses the command line, builds the syspage,
 * switches to high VA, then hands control to the kernel via kernel_entry().
 */
/*
 * Earliest possible cpupage and TLS — initialized before anything else.
 * get_cpunum() reads tp → TLS.__reserved2[0] → cpupage → cpu.
 * Both must be valid before the first kprintf.
 */
static struct cpupage_entry early_cpupage;
static struct _thread_local_storage early_tls;

void startup_entry(void)
{
    {
        extern uint64_t _boot_a0;
        early_cpupage.cpu = (unsigned long)_boot_a0;
        /*
         * Set up the S-mode register convention immediately:
         *   sscratch = 0 (no U-mode context)
         *   tp = &early_tls (fake TLS for get_cpunum())
         *
         * get_cpunum() reads tp+88 → cpupage, cpupage+24 → cpu.
         * Store &early_cpupage at TLS.__reserved2[0] (offset 88).
         */
        early_tls.__reserved2[0] = &early_cpupage;
        __asm__ volatile("csrw sscratch, zero");
        __asm__ volatile("mv tp, %0" :: "r"(&early_tls));
    }

    paddr_bits = arch_max_paddr_bits();

    board_init();

    setup_cmdline();

    cpu_startup();

#define INIT_SYSPAGE_SIZE 0x600
    init_syspage_memory(ws_alloc(INIT_SYSPAGE_SIZE), INIT_SYSPAGE_SIZE);

    /* Ship the pristine boot cmdline through the syspage so taskman
       can expose it at /sys/cmdline. */
    set_syspage_cmdline(boot_command_line_orig);

    /* Same channel for the FDT /compatible string: /sys/board. */
    {
        extern char board_compatible[];
        set_syspage_board(board_compatible);
    }

    hardware_init(_argc, _argv, envv);

    /*
     * Copy the local version of the system page we've built to the real
     * system page location we allocated in init_system_private().
     */
    write_syspage_memory();

    //
    // Tell the AP's that that the syspage is now present.
    //
    smp_hook_rtn();

    /*
     * Switch from PA to high VA. After this call, PC, sp, and ra
     * are all in the upper canonical half (KERNEL_VIRT_BASE + PA).
     * Identity mapping is still active, so _syspage_ptr (a PA) remains valid.
     */
    extern void switch_to_high_va(uintptr_t va_offset);
    switch_to_high_va(KERNEL_VIRT_BASE);

    kprintf("Startup complete, entering kernel...\n");
    kernel_entry(_syspage_ptr);

    /* Should never return */
    crash("kernel_entry returned!\n");
}

static void hook_dummy(void)
{
}

void (*smp_hook_rtn)(void) = hook_dummy;


// Replacement for some C library stuff to minimize startup size
// Fallback errno used only during very early boot, before any thread
// has a valid _thread_local_storage.  Once threads are running (taskman
// or even the idle threads), __get_errno_ptr() routes each access to
// the thread's own TLS->__errptr so there is no cross-thread race on
// a single global int.
int errno;

#include <sys/storage.h>

int *__get_errno_ptr(void)
{
    struct _thread_local_storage *tls;
    /* tp (x4) always holds the current thread's TLS pointer when the
     * thread is running; see __ker_exit / idle_tls setup. */
    __asm__ volatile ("mv %0, tp" : "=r"(tls));
    /* Reject obviously-invalid TLS (NULL or not in kernel VA range)
     * and any TLS that has not been initialised with __errptr. */
    if (tls && (uintptr_t)tls >= 0xffffffc000000000UL && tls->__errptr)
        return tls->__errptr;
    return &errno;
}


size_t __stackavail(void)
{
    return (size_t) ~0;
}

#include <ksymtab.h>
EXPORT_SYMBOL(kopt);
