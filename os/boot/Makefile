#
# Makefile for U-Boot boot script, and for deployment to RISC-V workstation
#

SCRIPT = boot.scr
REMOTE_HOST = freedom
REMOTE_DIR = /boot/qrv

all:
	mkimage -T script -A riscv -O linux -C none -n "Boot QRV" -d boot-qrv.txt $(SCRIPT)

deploy: $(SCRIPT)
	ssh $(REMOTE_HOST) mkdir -p $(REMOTE_DIR)
	scp $(SCRIPT) $(REMOTE_HOST):$(REMOTE_DIR)/
	scp ../kernel/arch/riscv/qrv-kernel.bin ../modpkg.cpio $(REMOTE_HOST):$(REMOTE_DIR)/
	if test -f ../test/nvme_p8.dat; then scp ../test/nvme_p8.dat $(REMOTE_HOST):$(REMOTE_DIR)/ ; fi

clean:
	rm -f $(SCRIPT)

.PHONY: all clean deploy
