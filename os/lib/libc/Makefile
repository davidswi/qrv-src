#
# Makefile for QRV-OS libc
#
# Produces:
#   libc.a   — static archive (linked into taskman.qkx)
#   libc.qrl — shared library (for user-space programs)
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include

CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I. -Iinc -include compat.h
CFLAGS   += -std=gnu17 -g -fPIC

OBJDIR = obj

# --- Source lists ---
STRING_SRCS = memcpy.c memmove.c memset.c memcmp.c memchr.c memccpy.c \
              strcmp.c strcpy.c strncpy.c strcat.c strncat.c \
              strchr.c strchrnul.c strrchr.c strlen.c strncmp.c strdup.c \
              strstr.c strlcpy.c strlcat.c \
              strspn.c strcspn.c strpbrk.c strsep.c \
              strcasecmp.c strtok.c bzero.c

STDLIB_SRCS = strtol.c strtoul.c strtoll.c strtoull.c \
              qsort.c bsearch.c abs.c labs.c div.c ldiv.c \
              atoi.c atol.c atoll.c getsubopt.c basename.c \
              getenv.c getopt.c fnmatch.c exit.c abort.c

QRV_SRCS = straddstr.c ltoa.c ultoa.c lltoa.c ulltoa.c itoa.c utoa.c \
           sigemptyset.c sigfillset.c sigaddset.c sigdelset.c sigismember.c \
           signal_state.c \
           tls.c \
           posix_id.c posix_stubs.c time.c \
           sopen.c openfd.c devctl.c netmgr_stub.c kdebug_stub.c dladdr_stub.c \
           sleepon.c iofdinfo.c nsec2timespec.c \
           spawnp.c spawn.c \
           delay.c tell64.c progname.c syspage_ptr.c \
           getpwent.c getgrent.c getspent.c \
           sha512.c crypt.c getpass.c \
           __getset_thread_name.c

POSIX1_SRCS = sleep.c write.c read.c close.c fstat.c fdatasync.c \
              sigprocmask.c sigaction.c fpathconf.c \
              setpgid.c setids.c tcsetpgrp.c tcsetsid.c \
              open.c stat.c access.c chdir.c chroot.c \
              getgroups.c sysconf.c \
              lseek.c dup.c kill.c \
              pipe.c waitpid.c getcwd.c isatty.c creat.c \
              tcgetattr.c tcsetattr.c tcgetpgrp.c \
              fcntl.c signal.c iodir.c _exit.c raise.c unlink.c \
              gettimeofday.c localtime.c strftime.c setjmp.c

ifeq ($(ARCH),riscv)
POSIX1_ASM_SRCS = _setjmp.S
else
POSIX1_ASM_SRCS =
endif

POSIX1A_SRCS = readlink.c confstr.c

UNIX_SRCS = wait4.c

XOPEN_SRCS = waitid.c

POSIX1B_SRCS = mem_offset.c mmap.c mprotect.c msync.c munmap.c nanosleep.c pwrite.c sched_yield.c

ALLOC_SRCS = rtld_malloc.c malloc.c

SUPPORT_SRCS = _vopen.c _connect.c _connect_entry.c _connect_ctrl.c \
               _connect_combine.c _connect_object.c _connect_fd.c _devctl.c \
               _notifyreadxv.c \
               __posixly_correct.c \
               _conf_destroy.c _conf_get.c _conf_set.c \
               __dir_keep_symlink.c assert.c \
               dbgprintf.c

DISPATCH_SRCS = dispatch.c dispatch_select.c \
                message.c data.c vec_util.c \
                resmgr.c resmgr_detach.c \
                thread_pool.c thread_pool_ctrl.c _thread_pool_thread.c

RESMGR_SRCS = resmgr_open_bind.c _resmgr_handler.c _resmgr_io_handler.c \
              _resmgr_connect_handler.c _resmgr_iofuncs.c _resmgr_ocb.c \
              _resmgr_unbind.c resmgr_msgread.c resmgr_msgreadv.c \
              resmgr_msgwrite.c resmgr_msgwritev.c resmgr_again.c \
              resmgr_pulse_attach.c _resmgr_link_alloc.c _resmgr_link_free.c \
              _resmgr_link_handler.c _resmgr_handle.c _resmgr_handle_grow.c \
              _resmgr_close_handler.c _resmgr_dup_handler.c \
              resmgr_endian.c \
              _resmgr_access.c _resmgr_disconnect_handler.c \
              _resmgr_io_func.c _resmgr_link_query.c \
              _resmgr_mmap_handler.c _resmgr_mount_handler.c \
              _resmgr_notify_handler.c _resmgr_openfd_handler.c \
              _resmgr_unblock_handler.c resmgr_devino.c resmgr_data.c \
              resmgr_pathname.c _resmgr_detach_id.c

IOFUNC_SRCS = iofunc_func_init.c iofunc_attr_init.c iofunc_open.c \
              _iofunc_open.c _iofunc_create.c _iofunc_misc.c _iofunc_lock.c \
              iofunc_llist_lock.c iofunc_sleepon.c \
              iofunc_stat.c iofunc_chmod.c iofunc_chown.c \
              iofunc_devctl_default.c iofunc_read_verify.c \
              iofunc_write_verify.c iofunc_check_access.c \
              iofunc_client_info.c iofunc_ocb_attach.c iofunc_ocb_detach.c \
              iofunc_time_update.c iofunc_unlink.c \
              iofunc_chmod_default.c iofunc_chown_default.c \
              iofunc_close_dup_default.c iofunc_close_ocb_default.c \
              iofunc_devctl.c iofunc_fdinfo_default.c \
              iofunc_lock_default.c iofunc_lock_ocb_default.c \
              iofunc_lseek_default.c iofunc_mmap_default.c \
              iofunc_ocb_calloc.c \
              iofunc_open_default.c iofunc_openfd_default.c \
              iofunc_pathconf_default.c iofunc_read_default.c \
              iofunc_stat_default.c iofunc_sync_default.c \
              iofunc_utime_default.c iofunc_unblock_default.c \
              iofunc_unlock_ocb_default.c iofunc_write_default.c \
              iofunc_attr_lock.c iofunc_attr_trylock.c \
              iofunc_attr_unlock.c \
              iofunc_close_dup.c iofunc_close_ocb.c iofunc_fdinfo.c \
              iofunc_lock.c iofunc_lseek.c iofunc_mmap.c \
              iofunc_openfd.c iofunc_pathconf.c iofunc_sync_verify.c \
              iofunc_unblock.c iofunc_utime.c \
              iofunc_notify.c iofunc_notify_trigger.c \
              iofunc_notify_remove.c

POSIX1D_SRCS = posix_spawnattr_getnode.c \
               posix_spawnattr_getpgroup.c posix_spawnattr_getrunmask.c \
               posix_spawnattr_getsched.c posix_spawnattr_getsig.c \
               posix_spawnattr_getstackmax.c posix_spawnattr_getflags.c \
               posix_spawnattr_support.c posix_spawnattr_private.c \
               posix_spawnattr_init.c \
               posix_spawn_file_getactions.c \
               posix_spawn_file_actions_support.c \
               posix_spawn_file_actions_private.c \
               posix_spawn_file_actions_init.c \
               posix_spawn.c posix_spawnp.c

SERVICES_SRCS = procmgr_session.c procmgr_detach.c pathmgr_link.c pathmgr_symlink.c sysmgr_confstr_set.c sysmgr_console_set.c \
	_rsrcdbmgr_pack.c rsrcdbmgr_create.c rsrcdbmgr_destroy.c rsrcdbmgr_attach.c rsrcdbmgr_detach.c \
	rsrcdbmgr_query.c rsrcdbmgr_minor_attach.c rsrcdbmgr_minor_detach.c \
	slog.c slogdata.c

ifeq ($(ARCH),riscv)
ATOMIC_SRCS = atomic_rv64.S
USER_SRCS = syscalls.c syschan_init.c
else
ATOMIC_SRCS =
USER_SRCS =
endif

PTHREAD_SRCS = pthread_self.c \
               pthread_mutex_init.c pthread_mutex_destroy.c \
               pthread_mutex_lock.c pthread_mutex_unlock.c pthread_mutex_trylock.c \
               pthread_mutexattr_init.c pthread_mutexattr_destroy.c \
               pthread_mutexattr_setrecursive.c \
               pthread_cond_init.c pthread_cond_destroy.c \
               pthread_cond_signal.c pthread_cond_broadcast.c \
               pthread_cond_wait.c pthread_cond_timedwait.c \
               pthread_condattr_init.c pthread_condattr_destroy.c \
               pthread_condattr_setclock.c \
               pthread_attr_init.c pthread_attr_setdetachstate.c \
               pthread_attr_setstacksize.c \
               pthread_attr_default.c \
               pthread_create.c pthread_detach.c pthread_exit.c \
               pthread_getspecific.c pthread_key_create.c \
               pthread_once.c pthread_setspecific.c pthread_key_data.c

ifeq ($(ARCH),riscv)
PTHREAD_ASM_SRCS = __my_thread_exit.S
else
PTHREAD_ASM_SRCS =
endif

KERCOVER_SRCS = timertimeout.c MsgSendsvnc.c

STDIO_SRCS = findfp.c stdio.c flags.c makebuf.c wsetup.c refill.c \
             fvwrite.c wbuf.c rget.c \
             fopen.c fclose.c fread.c fwrite.c fgets.c fflush.c \
             fgetc.c fputc.c fputs.c puts.c putc.c putchar.c \
             ungetc.c fileno.c feof.c ferror.c clearerr.c \
             fdopen.c ftell.c fseek.c setvbuf.c perror.c \
             vfprintf.c fprintf.c printf.c vprintf.c \
             snprintf.c sprintf.c vsnprintf.c strerror.c

# Object file lists (all go into obj/)
STRING_OBJS   = $(addprefix $(OBJDIR)/, $(STRING_SRCS:.c=.o))
STDLIB_OBJS   = $(addprefix $(OBJDIR)/, $(STDLIB_SRCS:.c=.o))
QRV_OBJS      = $(addprefix $(OBJDIR)/, $(QRV_SRCS:.c=.o))
POSIX1_OBJS   = $(addprefix $(OBJDIR)/, $(POSIX1_SRCS:.c=.o))
POSIX1_ASM_OBJS = $(addprefix $(OBJDIR)/, $(POSIX1_ASM_SRCS:.S=.o))
POSIX1A_OBJS  = $(addprefix $(OBJDIR)/, $(POSIX1A_SRCS:.c=.o))
POSIX1B_OBJS  = $(addprefix $(OBJDIR)/, $(POSIX1B_SRCS:.c=.o))
UNIX_OBJS     = $(addprefix $(OBJDIR)/, $(UNIX_SRCS:.c=.o))
XOPEN_OBJS    = $(addprefix $(OBJDIR)/, $(XOPEN_SRCS:.c=.o))
ALLOC_OBJS    = $(addprefix $(OBJDIR)/, $(ALLOC_SRCS:.c=.o))
SUPPORT_OBJS  = $(addprefix $(OBJDIR)/, $(SUPPORT_SRCS:.c=.o))
DISPATCH_OBJS = $(addprefix $(OBJDIR)/, $(DISPATCH_SRCS:.c=.o))
RESMGR_OBJS   = $(addprefix $(OBJDIR)/, $(RESMGR_SRCS:.c=.o))
IOFUNC_OBJS   = $(addprefix $(OBJDIR)/, $(IOFUNC_SRCS:.c=.o))
POSIX1D_OBJS  = $(addprefix $(OBJDIR)/, $(POSIX1D_SRCS:.c=.o))
SERVICES_OBJS = $(addprefix $(OBJDIR)/, $(SERVICES_SRCS:.c=.o))
ATOMIC_OBJS   = $(addprefix $(OBJDIR)/, $(ATOMIC_SRCS:.S=.o))
PTHREAD_OBJS  = $(addprefix $(OBJDIR)/, $(PTHREAD_SRCS:.c=.o))
PTHREAD_ASM_OBJS = $(addprefix $(OBJDIR)/, $(PTHREAD_ASM_SRCS:.S=.o))
KERCOVER_OBJS = $(addprefix $(OBJDIR)/, $(KERCOVER_SRCS:.c=.o))
STDIO_OBJS    = $(addprefix $(OBJDIR)/, $(STDIO_SRCS:.c=.o))
USER_OBJS     = $(addprefix $(OBJDIR)/, $(USER_SRCS:.c=.o))

ALL_OBJS = $(STRING_OBJS) $(STDLIB_OBJS) $(QRV_OBJS) $(POSIX1_OBJS) \
           $(POSIX1_ASM_OBJS) \
           $(POSIX1A_OBJS) $(POSIX1B_OBJS) $(UNIX_OBJS) $(XOPEN_OBJS) \
           $(ALLOC_OBJS) $(SUPPORT_OBJS) \
           $(DISPATCH_OBJS) $(RESMGR_OBJS) $(IOFUNC_OBJS) \
           $(POSIX1D_OBJS) $(SERVICES_OBJS) $(ATOMIC_OBJS) \
           $(PTHREAD_OBJS) $(PTHREAD_ASM_OBJS) $(KERCOVER_OBJS) \
           $(STDIO_OBJS) $(USER_OBJS)

ifeq ($(ARCH),riscv)
all: libc.a libc.qrl crt0.o
else
all: libc.a libc.qrl
endif

# Static archive (for taskman / kernel-mode linking — includes everything)
libc.a: $(ALL_OBJS)
	$(msg) AR $@
	$(Q)$(AR) rcs $@ $^

# Shared library (for user-space)
libc.qrl: $(ALL_OBJS)
	$(msg) LD $@
	$(Q)$(CC) -shared -nostdlib -Wl,-soname,libc.qrl -o $@ $^

# Pattern rules by source directory
$(OBJDIR)/%.o: string/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: stdlib/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: qrv/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1a/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1b/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: unix/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: xopen/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: alloc/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -Ialloc -c -o $@ $<

$(OBJDIR)/%.o: support/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: services/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: dispatch/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: resmgr/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: iofunc/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1c/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1d/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: kercover/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: stdio/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1/$(ARCH)/%.S | $(OBJDIR)
	$(msg) AS $@
	$(Q)$(CC) -I$(INCDIR) -I$(ARCHINCDIR) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: 1c/$(ARCH)/%.S | $(OBJDIR)
	$(msg) AS $@
	$(Q)$(CC) -I$(INCDIR) -I$(ARCHINCDIR) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: atomic/$(ARCH)/%.S | $(OBJDIR)
	$(msg) AS $@
	$(Q)$(CC) -I$(INCDIR) -I$(ARCHINCDIR) $(CFLAGS) -c -o $@ $<

$(OBJDIR)/%.o: $(ARCH)/%.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -fPIC -c -o $@ $<

# CRT0 — standalone object (not in libc.a), linked into every user-space program
crt0.o: $(ARCH)/crt0.S | $(OBJDIR)
	$(msg) AS $@
	$(Q)$(CC) -I$(INCDIR) -I$(ARCHINCDIR) $(CFLAGS) -c -o $@ $<

$(OBJDIR):
	$(Q)mkdir -p $@

clean:
	rm -rf $(OBJDIR) libc.a libc.qrl crt0.o

.PHONY: all clean
