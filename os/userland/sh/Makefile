#
# QRV System Shell, based on mksh
#
# Copyright (c) 19xx pdksh authors
# Copyright (c) 2002-2025 Thorsten Glaser <tg@mirbsd.org>
#
# Adaptation for QRV: Copyright (c) 2026 Yuri Zaporozhets <yuriz@qrv-systems.net>
#
# SPDX-License-Identifier: Apache-2.0
#

include ../../def.mk

INCDIR     = ../../include
ARCHINCDIR = ../../kernel/arch/$(ARCH)/include
LIBCDIR    = ../../lib/libc

OBJDIR     = obj

# -include mksh_config.h plays the role of mksh's autoconf.h.
CPPFLAGS += -I$(INCDIR) -I$(ARCHINCDIR) -I$(LIBCDIR) -I$(LIBCDIR)/inc \
            -Iinclude -Igen \
            -include $(LIBCDIR)/compat.h \
            -include mksh_config.h \
            -DMKSH_BUILD_R=599 -DMKSH_BUILDMEAT=1 -DMKSH_DONT_EMIT_IDSTRING

# mksh leans on a few warnings that we don't want fatal during the
# port; project warning policy (<= 10) is enforced at the tree level,
# not per-file.
CFLAGS   += -std=gnu17 -g -Wno-pointer-sign -Wno-sign-compare \
            -Wno-implicit-fallthrough

CRT0   = $(LIBCDIR)/crt0.o
LIBC   = $(LIBCDIR)/libc.qrl

PROG   = mksh

SRCS   = coproc.c edit.c eval.c exec.c expr.c funcs.c funcs_alias.c \
         funcs_io.c funcs_jobs.c funcs_read.c funcs_shctl.c funcs_test.c \
         funcs_time.c histrap.c io.c jobs.c lalloc.c lex.c main.c misc.c \
         shell.c shf.c strlcpy.c syn.c tbl.c tempfile.c tree.c ulimit.c \
         var.c

OBJS   = $(addprefix $(OBJDIR)/, $(SRCS:.c=.o))

all: $(PROG)

$(PROG): $(OBJS) $(CRT0) $(LIBC)
	$(msg) LD $@
	$(Q)$(LD) -nostdlib -o $@ $(CRT0) $(OBJS) $(LIBC)

$(OBJDIR)/%.o: %.c | $(OBJDIR)
	$(msg) CC $@
	$(Q)$(CC) $(CPPFLAGS) $(CFLAGS) -c -o $@ $<

$(OBJDIR):
	$(Q)mkdir -p $@

clean:
	rm -rf $(OBJDIR) $(PROG)

.PHONY: all clean
