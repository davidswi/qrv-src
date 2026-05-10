#
# Makefile for userland/ — all user-space programs
#
# 'install' copies binaries into ../modpkg/ for CPIO packaging.
#

include ../def.mk

MODPKG_DIR = ../modpkg

SUBDIRS = esh utils pidin devc-ser8250 devc-sersifive \
          devb-virtio devb-nvme fs-qrv mount pipe test \
          sloginfo lspci sh getty login

# Programs to install (dst:src pairs)
INSTALL_BIN  = esh:esh/esh ls:utils/ls cat:utils/cat pidin:pidin/pidin \
               authtest:utils/authtest \
               crypttest:utils/crypttest \
               devc-ser8250:devc-ser8250/devc-ser8250 \
               devc-sersifive:devc-sersifive/devc-sersifive \
               devb-virtio:devb-virtio/devb-virtio \
               devb-nvme:devb-nvme/devb-nvme \
               fs-qrv:fs-qrv/fs-qrv \
               login:login/login \
               mount:mount/mount \
               pipe:pipe/pipe \
               sloginfo:sloginfo/sloginfo lspci:lspci/lspci \
               mksh:sh/mksh
INSTALL_SBIN = shutdown:utils/shutdown syscmd:utils/syscmd \
               getty:getty/getty

all: build

build:
	$(Q)for d in $(SUBDIRS); do $(MAKE) -C $$d; done

install: build
	$(Q)mkdir -p $(MODPKG_DIR)/bin $(MODPKG_DIR)/sbin
	$(Q)for pair in $(INSTALL_BIN); do \
		dst=$${pair%%:*}; src=$${pair#*:}; \
		cp $$src $(MODPKG_DIR)/bin/$$dst; \
		$(STRIP) --strip-unneeded $(MODPKG_DIR)/bin/$$dst; \
	done
	$(Q)for pair in $(INSTALL_SBIN); do \
		dst=$${pair%%:*}; src=$${pair#*:}; \
		cp $$src $(MODPKG_DIR)/sbin/$$dst; \
		$(STRIP) --strip-unneeded $(MODPKG_DIR)/sbin/$$dst; \
	done
	# Remove any stale /init from before the namespace flip (it now
	# lives at /sbin/init).  Harmless if absent.
	$(Q)rm -f $(MODPKG_DIR)/init
	$(Q)cp init $(MODPKG_DIR)/sbin/init
	$(Q)chmod +x $(MODPKG_DIR)/sbin/init

clean:
	$(Q)for d in $(SUBDIRS); do $(MAKE) -C $$d clean; done

.PHONY: all build install clean
