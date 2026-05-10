#! /bin/mksh
#
# /usr/sbin/sysinit/level1.sh — first stage of the on-disk system init.
#
# By the time this runs, /sbin/init in the cpio modpkg has done the
# minimum needed to get here: brought up logging, the serial console,
# the NVMe driver, and mounted /usr.  Everything from here on lives
# on the disk and can be edited without rebuilding the cpio.
#
# Future stages (level2.sh, level3.sh) plug in here as the system
# grows: networking, additional resource managers, etc.
#

PATH=/bin:/sbin:/usr/bin:/usr/sbin
export PATH

echo
echo "Sysinit: level1 running."

# ----------------------------------------------------------------------
# Pull in any per-machine config (none yet — placeholder).
# Configuration files live under /usr/conf/sysinit/.
# ----------------------------------------------------------------------
if [[ -d /usr/conf/sysinit ]]; then
    for f in /usr/conf/sysinit/*.sh; do
        [[ -r "$f" ]] && . "$f"
    done
fi

# ----------------------------------------------------------------------
# Hand off to getty.  /dev/console is already the interrupt-driven
# serial console (init handed it over via `syscmd reopen`).
# ----------------------------------------------------------------------
echo
exec /sbin/getty
