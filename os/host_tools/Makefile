#
# Makefile for host_tools/ — utilities that run on the build host
#
# These are compiled with the HOST compiler (cc), not the cross-compiler.
#

PROGS = mkasmoff mkfs-qrv treeqrvfs

all: $(PROGS)

mkasmoff: mkasmoff.c
	$(CC) -Wall -Wextra -O2 -o $@ $<

mkfs-qrv: mkfs-qrv.c ../userland/fs-qrv/fs.h
	$(CC) -Wall -Wextra -O2 -o $@ $<

treeqrvfs: treeqrvfs.c ../userland/fs-qrv/fs.h
	$(CC) -Wall -Wextra -O2 -o $@ $<

clean:
	rm -f $(PROGS)

.PHONY: all clean
