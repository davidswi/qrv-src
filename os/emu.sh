#! /bin/bash

# Number of CPUs to emulate. 4 corresponds to SiFive Freedom U740
CPUS=4
# Set this to 'none' to run without BIOS
BIOS=/usr/lib/riscv64-linux-gnu/opensbi/generic/fw_dynamic.bin
# Module package (CPIO)
INITRD=modpkg.cpio

# Default mainfs device — passed to the kernel via cmdline so init can
# read it from /sys/cmdline and mount the partition on /usr.  Override
# with -mainfs=<dev> on the script command line.
MAINFS_DEV=/dev/nvme0n1p8

QEMU=qemu-system-riscv64

# Default backend: NVMe (the canonical layout used on the SiFive
# Unmatched).  The virtio block device is opt-in via -virtio-disk.
QEMUOPTS="-machine virt -bios $BIOS -kernel kernel/arch/riscv/qrv-kernel -m 256M -smp $CPUS -nographic
          -device pci-serial"

# Parse options.  Args we recognise are consumed; the rest pass
# through to the kernel cmdline via EXTRA_CMDLINE.
EXTRA_CMDLINE="-T"
ATTACH_VIRTIO=0
PASSTHROUGH=()
for arg in "$@"; do
    case "$arg" in
        -gdb)          QEMUOPTS+=" -s -S" ;;
        -virtio-disk)  ATTACH_VIRTIO=1 ;;
        -mainfs=*)     MAINFS_DEV="${arg#-mainfs=}" ;;
        *)             PASSTHROUGH+=("$arg") ;;
    esac
done

# ----------------------------------------------------------------------
# NVMe — always attached.  Backing store is test/nvme.img (192 MiB),
# auto-created on first use.  The image is laid out as 8 × 16 MiB GPT
# partitions; p8 is qrvfs marked with the QRV partition type GUID,
# mirroring the canonical layout used on the SiFive Unmatched (NVMe
# p8 = QRV).  Same modpkg.cpio boots bit-identical on QEMU and bare
# metal — only this image differs.
#
# Two-file split kept around for hardware deployment:
#   test/nvme_pre.dat  — primary GPT + p1..p7 (mostly zeros), 112 MiB
#   test/nvme_p8.dat   — qrvfs partition contents, 16 MiB
# Concatenating them and zero-padding to 192 MiB reproduces nvme.img.
# nvme_p8.dat is exactly the bytes you'd `dd` to a real NVMe partition
# to mirror this development image onto silicon.
#
# Init mounts $MAINFS_DEV (default /dev/nvme0n1p8) at /usr after
# reading the device from /sys/cmdline.
# ----------------------------------------------------------------------
mkdir -p test

if [[ ! -s test/nvme.img ]]; then
    echo "Creating test/nvme.img (192 MiB, GPT, 8 × 16 MiB, p8 = QRV)..."

    # Step 1: lay the GPT for an 8-partition / 16-MiB-each / 192-MiB
    # disk on a temporary file so mkgpt.py sees the full disk size.
    TMP_GPT=$(mktemp -u /tmp/qrv-gpt.XXXXXX.img)
    truncate -s 192M "$TMP_GPT"
    ./host_tools/mkgpt.py --qrv 8 "$TMP_GPT" 16 16 16 16 16 16 16 16 \
        >/dev/null

    # Step 2: extract bytes [0 .. p8_start) into nvme_pre.dat.
    # p8 starts at LBA 34 + 7 × 32768 = 229410 (= offset 112 MiB).
    dd if="$TMP_GPT" of=test/nvme_pre.dat bs=512 count=229410 \
        status=none
    rm -f "$TMP_GPT"

    # Step 3: build mkfs-qrv on demand, then lay the qrvfs starter
    # tree directly into test/nvme_p8.dat.  No intermediate file.
    make --no-print-directory host_tools/mkfs-qrv >/dev/null
    P8_ROOT=$(mktemp -d)
    mkdir -p "$P8_ROOT/bin"             \
             "$P8_ROOT/sbin"            \
             "$P8_ROOT/sbin/sysinit"    \
             "$P8_ROOT/conf"            \
             "$P8_ROOT/conf/sysinit"    \
             "$P8_ROOT/home/qrvuser"    \
             "$P8_ROOT/share"
    cp userland/sysinit/level1.sh "$P8_ROOT/sbin/sysinit/level1.sh"
    chmod +x "$P8_ROOT/sbin/sysinit/level1.sh"
    echo "QRV /usr starter tree." > "$P8_ROOT/share/README"
    cat > "$P8_ROOT/home/qrvuser/.profile" <<'EOF'
# qrvuser default login profile.
echo
echo "Welcome to QRV!"
echo
EOF

    # /usr/conf/{passwd,shadow,group} — credentials shipped with the
    # dev image so login(1) can authenticate against them.  Hashes
    # produced on the host with `mkpasswd -m sha-512 -S <salt> <pw>`,
    # bit-compatible with QRV libc's crypt(3) output.
    #   root    -> QRV
    #   qrvuser -> qrv
    cat > "$P8_ROOT/conf/passwd" <<'EOF'
root:x:0:0:root:/root:/bin/mksh
qrvuser:x:1000:1000:QRV default user:/home/qrvuser:/bin/mksh
EOF
    cat > "$P8_ROOT/conf/shadow" <<'EOF'
root:$6$qrvtest1$3XPEU5VrRl9j/t4sn1XZ82diIbsV0nEXAmym72xmSixH/ugRMmQjDKC.3meCu/rrFmCPvvy5HS2q9i.DwRZRe.:::::::
qrvuser:$6$qrvtest2$NJlrC5hB/.s5cDpDltqF4Uo0pE/GQW/tz2RDgA4F6nDYakPaTHzGBuRzNnMmVc7WvxdeCMWzZlariDNpdbntj/:::::::
EOF
    cat > "$P8_ROOT/conf/group" <<'EOF'
root:x:0:
qrvuser:x:1000:
EOF
    chmod 600 "$P8_ROOT/conf/shadow"

    host_tools/mkfs-qrv -s 16 test/nvme_p8.dat "$P8_ROOT" >/dev/null
    rm -rf "$P8_ROOT"

    # Step 4: assemble nvme.img = nvme_pre.dat + nvme_p8.dat, padded
    # to the full 192 MiB disk size so QEMU sees a sane GPT.
    cat test/nvme_pre.dat test/nvme_p8.dat > test/nvme.img
    truncate -s 192M test/nvme.img

    echo "  test/nvme_pre.dat  ($(stat -c %s test/nvme_pre.dat) bytes)  — GPT + p1..p7"
    echo "  test/nvme_p8.dat   ($(stat -c %s test/nvme_p8.dat) bytes)   — qrvfs (= p8)"
    echo "  test/nvme.img      ($(stat -c %s test/nvme.img) bytes)  — concatenation, padded"
fi
QEMUOPTS+=" -drive file=test/nvme.img,if=none,format=raw,id=nvm0"
QEMUOPTS+=" -device nvme,drive=nvm0,serial=qrv-test"

# ----------------------------------------------------------------------
# Virtio block device — opt-in via -virtio-disk.  Backing store is
# test/fs.img (a flat qrvfs).  Attached as /dev/vblk0 inside the
# guest.  Useful for exercising the devb-virtio path independently
# of NVMe.
# ----------------------------------------------------------------------
if [[ $ATTACH_VIRTIO -eq 1 ]]; then
    # Create qrvfs filesystem image if it doesn't exist (or is empty)
    if [[ ! -s test/fs.img ]]; then
        echo "Creating test/fs.img..."
        make fsimg
    fi
    QEMUOPTS+=" -drive file=test/fs.img,if=none,format=raw,id=x0"
    QEMUOPTS+=" -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0"
fi

# Any unrecognised script args we pass through to the kernel cmdline.
if [[ ${#PASSTHROUGH[@]} -gt 0 ]]; then
    EXTRA_CMDLINE+=" ${PASSTHROUGH[*]}"
fi

# For SMP controls, also look for: smp_dispatch_enabled

# If the modpkg file exists, use it
[[ -e $INITRD ]] && QEMUOPTS+=" -initrd $INITRD"

# Append the command line for the system.
# Default: INFO level.  Use -v for DEBUG, -vv for TRACE.
# mainfs= is read by /sbin/init from /sys/cmdline.
CMDLINE="-Dsbi $EXTRA_CMDLINE mainfs=$MAINFS_DEV"

$QEMU $QEMUOPTS -append "$CMDLINE"
