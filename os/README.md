# QRV Operating System

QRV is a 64-bit reimplementation of QNX Neutrino 6.4 for RISC-V, built from
the publicly released QNX sources (~2009). The name "QRV" deliberately avoids
any association with QNX or BlackBerry.

The project started on Christmas Eve 2020. The grand goal is to bring QNX's
microkernel architecture -- message-passing IPC, resource managers, transparent
distributed processing -- to modern 64-bit hardware, starting with RISC-V.

Blog with porting notes and insights: https://r-tty.blogspot.com


## Current Status (v0.27)

**Multi-user interactive login.**  Boot reaches a `login:` prompt;
`root` (password `QRVsys`) or `qrvuser` (password `VRQ!`) drops
through `getty(1)` → `login(1)` → real `crypt(3)` SHA-512
verification against `/etc/shadow` → `setgid()`+`setuid()` →
`exec` of the user's shell from `/etc/passwd` (mksh).  No prior
QRV revision had real authentication: every process ran as
nominal-uid `0` because the cred-getters were stubs.  The whole
namespace is now Linux-style: the cpio `modpkg` is mounted at `/`
(not `/rd`), `/usr` is `qrvfs` on NVMe partition 8 mounted by
`/sbin/init` from the kernel cmdline's `mainfs=`, and `/etc` is a
symlink into `/usr/conf/`.

**What's new in v0.27:**

- **`getty(1)` + `login(1)`**: full POSIX-shaped login flow,
  added as fresh user-space sources.  Banner formatted as
  `QRV <ver> (<build-date>) on <board>` (read live from
  `/sys/version` and `/sys/board`); raw login-name read in
  the canonical line discipline; `posix_spawn` of `/bin/login`
  with the typed name; password read via `getpass(3)` (echo
  off through `tcsetattr`); `crypt(3)` compare; cred drop;
  `exec` of the entry from `/etc/passwd`.  Self-respawning so
  init doesn't need a respawn clause.
- **mksh as the primary interactive shell**.  Imported and
  ported to QRV: no `fork()` (uses `posix_spawn`), no jobs
  framework that needs SIGCHLD, line-editor in raw-mode
  emacs-keys + arrow keys + history navigation, `id` builtin,
  bash-style `[\w]\$ ` PS1 expanded at every prompt print, and
  history numbering fixed (the off-by-one in `history_count`
  that hid the most recent entry from arrow-up).  esh stays in
  the tree as the rescue shell.
- **libc cred-getters rewritten the openqnx way**: `getuid()`,
  `geteuid()`, `getgid()`, `getegid()` are now thin wrappers
  over `ConnectClientInfo(-1, &info, 0)` — a kercall that
  returns the calling process's own `_client_info` directly,
  avoiding self-MsgSend deadlock without needing a
  `__pid == PROCMGR_PID` short-circuit.  This closed two
  long-standing bugs (rgid lost on setid drop; euid race
  during loader→ELF entry) by construction
- **`/etc/passwd`, `/etc/shadow`, `/etc/group`** with full
  field semantics; new `lib/libc/qrv/getpwent.c`,
  `getgrent.c`, `getspnam.c` parsers; `crypt(3)` SHA-512
  modular implementation under `lib/libc/qrv/crypt_sha512.c`;
  `getpass(3)` with proper terminal-state save/restore.  Salt
  + hash format: `$6$<salt>$<sha512>` (modular crypt format,
  10000 rounds)
- **`/sys` filesystem**: read-only resmgr published by taskman
  exposing `cmdline`, `version`, `board` (and a couple of
  others) — sysfs-shaped but minimal.  `/sbin/init` now reads
  `mainfs=...` from `/sys/cmdline` to decide where to mount
  `/usr` from
- **Namespace flip**: cpio modpkg now mounts at `/` instead of
  `/rd`; `/etc` is a symlink to `/usr/conf` (resolved by an
  enhanced `cpiofs` symlink walker); `/usr` is mounted from
  `/dev/nvme0n1p8` by `/sbin/init`; the on-disk init stages
  `/usr/sbin/sysinit/levelN.sh` take over after that and can
  be edited without rebuilding the cpio
- **Canonical-mode line discipline** in both `devc-ser8250` and
  `devc-sersifive` (proper `ICANON`/`ECHO`/`ECHOE`/`ECHOK` +
  `VERASE`/`VKILL` honoured, both `0x08` and `0x7F` accepted as
  Backspace).  `tcsetattr` toggles between cooked (login: typing)
  and raw (mksh's line editor) cleanly.  Backspace works at the
  login prompt; arrow-up works at the mksh prompt
- **`syscmd reopen`**: small utility that switches the
  kernel-side `/dev/console` symlink atomically (taskman
  unlinks + `pathmgr_symlink`).  Used by `/sbin/init` to hand
  the system console over from the polled SBI debug port to
  the interrupt-driven serial driver.  See `chapter07.tex`
  §7.3 for the kernel-to-kernel `MsgRead` race that surfaced
  during this work
- **`make distclean`**: wipes `fs.img` and `nvme.img` on top of
  what `make clean` does, so rebooting from a truly fresh tree
  is one command
- **Build system additions**: `host_tools/mkfs-qrv` invoked from
  `emu.sh` to lay a starter `/usr` tree onto `nvme0n1p8` on
  first run; `/etc/passwd` / `/etc/shadow` / `/etc/group`
  shipped pre-populated for the development image
- **Documentation**: PortingStory `chapter07.tex` §7.3 ("An
  intermittent 'Bad address' on the system console hand-off")
  walks through the kernel-to-kernel `MsgRead` BUFF_MSG fault
  found during this work — the same MMU-replication family as
  chapters 4 and 6, in a different region of the kernel half

**What's new in v0.25:**

- **`mount -t qrv /dev/nvme0n1p8 /disk2`**: a qrvfs filesystem
  written to NVMe partition 8 by the host `mkfs-qrv` tool is mounted
  read-only at `/disk2` and read through `cat`, with all four
  resmgrs (`devb-nvme`, `fs-qrv` on p8, `devb-virtio`, `fs-qrv` on
  `/dev/vblk0`) running simultaneously.  `fs-qrv` accepts positional
  `[-o opts] <device> <mountpoint>` so `/bin/mount` can spawn it.
  `emu.sh` mirrors the bare-metal layout — same `modpkg.cpio` boots
  on either target without rebuild
- **Custom QRV partition type GUID** `51525611-322e-4017-bae8-e4d9c9d4e979`
  — every byte traceable: ASCII `QRV`, ASCII `DC1`, the SGR `'2'`
  for ANSI green, KOI-7 + UCS-2 of Cyrillic Ю/З, EBCDIC `YURIMZ`,
  and `0x79` for the digits 7/9 (also Yuri's birth year).  Valid
  RFC 4122 UUIDv4 by construction.  `mkgpt.py` accepts `--qrv N`
  to mark a partition with this GUID
- **`mkfs-qrv` data-area zero-init skipped**: 2 GiB partition
  initialised in well under a second instead of 30+ seconds, via
  `BLKZEROOUT` on block devices and sparse `ftruncate` on regular
  files.  Free data blocks are tracked by the bitmap, so their
  byte content doesn't need to be zero — only the metadata range
  (~600 KiB) needs initialising no matter how large the partition
- **DesignWare iATU programming for FU740**: new
  `servers/pci/pci_dw_atu.c` does per-access region-0 re-aiming
  following FreeBSD `pci_dw_read_config` / Linux
  `dw_pcie_other_conf_map_bus`.  The FU740 "config" memory window
  is not flat ECAM — the iATU encodes CFG TLPs with a different bit
  layout than ECAM, so each non-root config access must re-aim
  before the read or write reaches the right device.  Mode
  auto-detected (legacy at DBI+0x900 vs unroll at DBI+0x300000).
  Validated on the Unmatched: `unroll` mode detected, full PCIe
  topology enumerated through real DW silicon
- **`sync_hash` keyed on the calling process**: long-standing
  `EBUSY` (`-16`) on a *second* instance of the same resmgr binary
  during `pthread_mutex_init` finally pinned down.  RISC-V's
  `cpu_pageman_vaddrinfo` returns a lexical `VA_TO_PA` bias
  subtraction, so two processes spawned from the same ELF compute
  identical "physical" addresses and collide on the singleton-obp
  key.  Fix: in `pageman_vaddr_to_memobj` and `pageman_munmap`,
  return the calling `tProcess *` as the hash object for private
  mutexes.  Full narrative in `doc/tex/PortingStory/chapter07.tex`
  §7.1.  x86_64 was unaffected (real page-table walks)
- **DesignWare PCIe MSI controller (Stages 1–3)**: FDT parser for
  `reg-names` / `interrupt-names`, idempotent commit so FU740's
  `(reg, reg-names, interrupts, interrupt-names)` order resolves
  the named entries correctly; new `dw_pcie_msi` hwinfo child
  device under the PCI bus; new `pci_dwmsi.c` brings up the MSI
  controller (mmap DBI, allocate target page, program ADDR/ENABLE,
  attach IST to the aggregate PLIC IRQ).  Per-vector pulse
  dispatch to drivers is Stage 4 (deferred)
- **PCIe INTx interrupt-driven NVMe (QEMU virt)**: end-to-end INTx
  wiring — three latent bugs in INTx allocation fixed in turn
  (libpci missing `PCI_INIT_IRQ`, IRQ resource pool unseeded,
  `ecam_avail_irq` returning unswizzled list).  New
  `devb-nvme/nvme_ist.c` drains both admin and I/O CQs on every
  wake (INTx is shared) and signals a per-queue `mutex/cv/done`
  gate.  `nvme_exec_cmd` now uses the gate when `ist_ready`,
  polls otherwise.  Documentation in `PortingStory/chapter07.tex`
  §7.2
- **Recursive kernel mutex fix**: `kernel/kmutex.c`'s
  `mutex_init()` with `PTHREAD_RECURSIVE_ENABLE` was using
  `KMUTEX_RMUTEX_INIT` which sets `owner` to
  `QRV_SYNC_INITIALIZER` (`0xFFFFFFFF`) — a sentinel meant for
  static pthread mutexes that go through `SyncMutexLock_r`.
  Kernel mutexes never enter the sync subsystem; their CAS spin
  waited for `owner == 0` forever.  Plus `taskman/sys/support.c`
  now uses recursive attr for the per-prp mutex (matched the
  fallback) — reentrant `taskman` paths take the same prp's mux
  twice on one thread (`QueryObject` → handler → `proc_lock_pid`
  same pid), and the previous error-check `EDEADLK` crash()ed
- **`vfprintf` NUL-byte truncation fix**: `PRINT(ox, 2)` and
  `PRINT(&sign, 1)` stash *pointers* to stack-locals into the
  `iov` vector for deferred `__sfvwrite` consumption, but the
  next iter resets those locals to `'\0'` before they're read —
  emitting a stray NUL byte mid-string that truncated every C-
  string consumer.  Surfaced as `pci_slogf("%#lx PLIC IRQ %u")`
  rendering as `0xe00000000/0`.  One-line fix: `FLUSH()` at the
  end of the `pforw` block.  13-test regression coverage in
  `userland/test/printf_test.c`
- **Userland test suite**: 23 new `Sync*` syscall tests + 13
  printf-formatting tests.  All 61 tests pass on QEMU virt
- **Flat libpci MSI-X API (groundwork)**: public client-side
  `pci_device_msix_enable` / `pci_device_msix_disable` in
  `include/pci/pci.h`; new `servers/pci/pci_msix.c` server-side
  handler that uses the DW MSI slot pool when live.  No driver
  uses it yet (Stage 4 of MSI work)

**What's new in v0.24:**

- **NVMe driver brought up read-only on QEMU virt** in five
  phases (3a–3e): GPT parser library (`libgpt`); controller
  reset/enable + admin queue + Identify; I/O queue pair + first
  Read; resmgr surface (`/dev/nvme0n1`); GPT partitions
  attached as `/dev/nvme0n1pN`.  Read-only (writes return
  `EROFS`); reads round-trip through PCIe config space, MMIO
  doorbells, admin + I/O queues, and PRP-mapped bounce buffers
- **`lib/libpci`**: client library modeled on QNX 8.0 libpci.
  Talks to `pci-server` over `/dev/pci`; device handles, BAR
  mapping, IRQ allocation, capability walk
- **`kernel/pci`**: PCIe host bridge published to hwinfo from
  the kernel's FDT pass; `pci-server` reads ECAM base/size, INTA
  PLIC vector, host-bridge IO/MEM/prefetch windows from there
  (no hardcoded platform table)
- **`pci_device_find` delegated to `pci-server`'s enumerated
  list**: previously walked config space itself via 256 × 32 × 8
  `MsgSend` calls; ~5 s pause in init script eliminated.  Boot
  reaches the shell prompt comfortably under 10 s
- **`devctl.h` cleanup**: `dcmd` is `unsigned` end-to-end.
  `__DIOF`/`__DIOT`/`__DIOTF` cast to `(unsigned)`;
  `struct _io_devctl.dcmd` is `_Uint32t`; all drivers + handlers
  strip the now-redundant `(unsigned)` casts.  Zero warnings
- **Userland mount tooling**: `/bin/mount` that spawns the
  filesystem driver named by `-t`; standalone POSIX `cat`
  exercising the `posix_spawn` path
- **`host_tools/mkfs-qrv`**: writes a complete qrvfs filesystem
  to an image file (used by `emu.sh` to populate the partition
  that v0.25 mounts)
- **Documentation**: SysArch ch02 (cross-address-space data
  transfer), ch05 (resource-manager paradigm + `devc-sersifive` +
  `devb-nvme`); PortingStory `\csr` and `\inst` macros for
  consistent RISC-V typesetting; `doc/md/qrvfs_vs_ext2.md`

**What's new in v0.23:**
- **Daemon-spawn hang root-caused and fixed** (was ~10 % across
  v0.22/v0.23): `kerext_process_shutdown()` on process exit updated
  `aspaces_prp[remote_cpu]` directly but did not touch the remote
  hart's `satp` CSR.  `memmgr.mdestroy()` immediately after freed
  the dying pgdir's phys page; `pa_alloc` then handed the PA to
  `loader_elf` for the next-daemon-to-spawn, whose ELF bytes
  overwrote the old PTEs, and the idle remote hart's next TLB miss
  walked them as page-table entries — infinite double-fault in
  `__strap_entry` trying to save registers to a now-unmapped kernel
  stack.  Caught live in gdb on 2026-04-22; full diagnosis and fix
  narrative in `doc/tex/PortingStory/chapter04.tex` Part II.  Fix
  restores the openqnx-proven `IPI_TLB_SAFE` round-trip that a
  previous session had "optimised" away
- **`devc-sersifive`**: new user-space driver for the SiFive
  FU540/FU740 UART (TXDATA/RXDATA/TXCTRL/RXCTRL/IE/IP/DIV layout).
  Same IST + MsgSendPulse architecture as devc-ser8250.  Discovers
  hardware via a new `sifive-uart` hwinfo entry; silently exits if
  absent, so the init script runs both 8250 and sersifive drivers
  and each finds its own hardware.  Validated on the Unmatched:
  interactive shell, `ls`, `pwd`, `pidin irq`, `pidin info`, `echo`,
  `shutdown`
- **PLIC: FreeBSD-style priority masking + deferred complete**.
  Previous revisions masked the PLIC by toggling the per-hart
  S-enable bits; on FU740 silicon that left the gateway unable to
  re-deliver a source to the previously-enabled harts.  Now S-enable
  is set once at attach and kept stable; priority 0/1 acts as the
  mask gate.  Complete for IST-dispatched sources is deferred until
  the IST has drained the device (avoids one-spurious-IRQ-per-real-
  IRQ that silent-broke RX on real hardware even when it "worked"
  on QEMU)
- **FDT-driven PLIC S-mode contexts**: previous revisions computed
  per-context offsets assuming every hart owns both M-mode and
  S-mode contexts in (M,S) pairs from hart 0 — correct on QEMU
  virt but not on FU540/FU740, where hart 0 is an E-mode monitor
  core with only an M-mode context.  Now computed from the FDT
  `cpu@N` layout
- **Stall watchdog**: now requires both ≥ 1 s of no-kprintf progress
  AND ≥ 1 s of one CPU continuously holding the kernel lock before
  firing.  Kills the post-prompt-idle false-positive class, only
  speaks up on genuine wedged kercalls
- **Porting Story chapter 4**: extended with Part II — the live gdb
  session, the `satp`-points-at-module-code smoking gun, the single
  one-line ProcessShutdown "optimisation" that caused ~10 % of
  daemon-spawn boots to hang, and the closing observation that all
  three SMP-MMU ghosts across v0.22 and v0.23 (fs-qrv hang,
  `0x40116` `ra`-corruption, daemon-spawn silent hang) were
  manifestations of kernel aspace bookkeeping drifting away from
  the hardware MMU state

**What's new in v0.22:**
- **fs-qrv silent hang fixed**: the long-standing intermittent hang
  after "Starting fs-qrv" at 100% host CPU is resolved.  Root cause:
  `cpu_pgdir_create()` snapshotted the kernel's L2 entries into each
  user pgdir at process creation; kernel mappings added later (e.g.
  a thread kernel stack in a fresh 1 GiB Sv39 slot) were invisible
  under those user `satp`s, so the kernel would store-page-fault
  during trap prologue save.  Fixed by pre-allocating empty L1
  pages for every kernel L2 slot at the end of `init_mmu`, so all
  pgdirs **share** those L1 pages by reference.  Full narrative in
  `doc/tex/PortingStory/chapter06.tex`
- **0x40116 `ra`-corruption crash class fixed** (same root cause):
  pre-fix ~10% crash rate → 0/50 post-fix
- **Event-driven serial RX**: `devc-ser8250` no longer polls with
  `TimerTimeout(50ms)`; RX goes through a reply-block + IST pulse
  handler that `MsgReply`s when a byte arrives.  Works with
  `--disable-timer`; zero latency at any `CONFIG_TIMER_HZ`
- **Per-IRQ fire counter**: every attached IRQ now has a lifetime
  fire counter; `pidin -F irqs` prints it.  Indispensable for
  telling "IRQ not firing" from "IRQ fires but stuck downstream"
- **Named RISC-V cause constants**: new `fault.h` with
  `RISCV_EXC_*` (13 exceptions) and `RISCV_INT_{SSW,STIMER,SEXT}`
  + predicates.  No more `scause == 5` magic numbers
- **CONFIG_DEBUG_{PRIL,VECTOR}** compile and run clean.  Enabling
  them exposed a real bug in `procmgr_exit`: `reply_queue` is a
  LINK2 list, not a pril list; `pril_rem` on it was corrupting
  state silently
- **Per-thread errno**: kernel had a single global `errno`,
  causing cross-thread races → phantom threads in `pidin`.  Now
  per-thread via TLS `__errptr`.  0/40 phantoms (was frequent)
- **-P 1 boot hang fixed** (uniprocessor regression): 4 distinct
  gaps closed across driver IST priority, SIGEV_INTR priority,
  the `__kercall_dispatch` fast path, and trap-return event drain
- **PCI bring-up**: FDT parsing of PCI ECAM, `pci-server` resource
  manager at `/dev/pci`, `lspci` userland utility.  First concrete
  device enumeration on QEMU virt
- **System logging**: `slogger` daemon + `sloginfo` consumer,
  `slogf()` libc helper
- **Tracelogger on crash**: `-T` kernel boot option auto-starts
  the instrumentation tracelogger; S-mode crash dumps the ring to
  the console (last ~hundred events before the fault)
- **`--disable-timer` boot option**: hard-off the S-mode timer.
  Invaluable for isolating timer-driven bugs from the rest
- **PLIC correctness**: lost-interrupt race in the trap-handler
  drain window fixed; IRQs enabled only on OS-active harts (no
  more IRQ loss on `-P N < board_smp_num_cpu`)
- **Warnings: 559 → 0** across six sweeps.  LP64 sign-conversion,
  truncation, minmax helpers, trace-path pointer-vs-integer
  comparisons, `-Wparentheses`, `-Wunused-function` all clean with
  heavy flags enabled
- **libc cleanup**: LP64-only `_intsup.h` (200 → 42 lines);
  `cdefs.h`/`features.h`/`platform.h` stripped of 32-bit and
  big-endian dead paths; `_ansi.h`/`_pack1.h`/`_packpop.h` deleted;
  `qnx/` → `qrv/` rename; `sched_aps.h` deleted (APS not part of
  QRV); `vfprintf` trailing-space bug fixed
- **Documentation**: Porting Story chapters 3 (debugging
  techniques), 5 (fault-service RPC), and 6 (fs-qrv hang forensics
  and resolution) added or expanded; SysArch ch. 8 + Porting ch. 2
  on tracing/instrumentation

**What works:**
- **Multi-user interactive login** via `getty` + `login`, with
  real password verification (`crypt(3)` SHA-512) against
  `/etc/shadow`, drop to the user's uid/gid, and exec of the
  shell from `/etc/passwd`.  Two accounts shipped: `root` and
  `qrvuser`
- **mksh** as the primary interactive shell: line-editor in raw
  mode, arrow-up/down history navigation, emacs-style key
  bindings, `[\w]\$ ` PS1 with cwd + privilege expansion,
  `posix_spawn`-based job startup (no `fork`)
- **Linux-style filesystem layout**: cpio mounted at `/`, `/usr`
  on NVMe partition 8 (`qrvfs`), `/etc` symlinked into
  `/usr/conf`, on-disk `levelN.sh` init stages editable without
  rebuilding the cpio
- **`/sys` filesystem**: read-only sysfs-style namespace for
  `/sys/cmdline`, `/sys/version`, `/sys/board`
- **Bare-metal interactive shell on the SiFive HiFive Unmatched**
  through its own native UART (FU740 `sifive,uart0`, non-16550
  layout).  The SBI-polling `/dev/text` fallback is no longer
  required
- **Canonical-mode line discipline** in both UART drivers, with
  `tcsetattr` honoured cleanly so mksh's line editor flips the
  tty to raw on entry to its read loop and restores on exit
- **Interrupt-driven console on QEMU** via `devc-ser8250`: shell
  reads input and writes output through PLIC interrupts
- **SMP process lifecycle**: processes spawn, run, and exit reliably
  on 4 CPUs — process termination, address space teardown, and
  resource cleanup all work correctly across CPUs
- **No signals**: pulse-based system channel replaces the entire
  POSIX signal subsystem (~2000 LOC removed in v0.19)
- **Two-thread model**: every user process has a system thread for
  pulse-based notifications (termination, shutdown, future extensions)
- **Stay-resident resource managers**: `devc-ser8250` and `devb-virtio`
  call `procmgr_detach()` after initialization
- **Shutdown and reboot**: `shutdown` powers off; `shutdown -r` reboots
- **User-space programs**: `ls` (showing symlink targets),
  `pidin`, `shutdown`, `cat`, `lspci`, `mount`, `syscmd`,
  `sloginfo`, `id` (mksh builtin) — all dynamically-linked
- **Path resolution**: full QNX resource manager protocol round-trip,
  including symlink resolution at the cpio layer (`/etc → /usr/conf`)
- **NVMe**: read-only block driver, GPT partitions, `qrvfs`
  filesystem on partition 8 — proven on QEMU virt and SiFive
  HiFive Unmatched silicon
- SMP boot (4 CPUs via SBI HSM), QNX-style `inkernel` protocol
- In-kernel ELF linker loads `libc.qrl` (ET_DYN) and links
  `taskman.qkx` against the kernel + libc symbol tables
- Cooperative context switching with 1 ms tick (`CONFIG_TIMER_HZ=1000`)
- Runtime linker (`ld-qrv.so`) self-relocates with zero PLT imports
- Real pthread mutex/condvar/TLS via RISC-V `tp` register
- Kconfig-based configuration (`make menuconfig`)

**Next goals:**

- Root-cause the kernel-to-kernel `MsgRead` `EFAULT` from
  `chapter07.tex` §7.3 — same MMU-replication family as chapters
  4 and 6, manifesting on slab-allocated kernel memory rather than
  thread kernel stacks
- Writable `qrvfs` (mounts are still read-only)
- An `ext4` read-only driver so QRV can pick up partitions
  formatted by Linux directly, without `mkfs-qrv`
- `time()` via the SiFive Unmatched's DA9063 RTC
- Stage 4 of MSI-X: `devb-nvme` switching from shared INTx to
  per-vector pulse dispatch via `pci_device_msix_enable`
- `utmp`/`wtmp`/`lastlog` on top of an in-memory `tmpfs` (the
  `/var` half of the namespace) so login sessions show up in
  `who(1)` / `last(1)`


## How It Differs from QNX 6.4

QRV is not a patch on top of QNX. It is a ground-up reworking of the original
32-bit ILP32 codebase into a 64-bit LP64 system, with substantial
architectural simplifications:

| QNX 6.4 | QRV |
|---------|-----|
| ILP32 (32-bit pointers, sizes) | LP64 throughout |
| Image Filesystem (IFS) via `mkifs` | CPIO module package (`modpkg.cpio`) |
| Separate startup + procnto binaries | Startup and kernel linked into one binary |
| Callouts, mini-drivers (mdriver) | Removed; direct hardware abstraction |
| Adaptive Partition Scheduling (APS) | Removed |
| POSIX signals (SIGCHLD, SIGKILL, etc.) | Removed; pulse-based system channel |
| "procnto" | Renamed to **taskman** |
| "Neutrino" branding | Purged from the codebase |
| x86, ARM, MIPS, SH, PPC | RISC-V 64-bit (primary), x86-64 (secondary) |
| QNX Momentics build system (qmake) | Plain GNU Make + Kconfig |


## Architecture

QRV preserves the core QNX microkernel architecture: all services (process
management, memory management, filesystem namespace) run inside a single
privileged process called the **Task Manager** (`taskman`), while the
nanokernel handles only message passing, scheduling, synchronization, and
interrupt dispatch.

```
                    User mode (U-mode)
    +-----------+   +-----------+   +-----------+
    | process 1 |   | process 2 |   |    ...    |
    +-----+-----+   +-----+-----+   +-----+-----+
          |               |               |
    ======|===============|===============|======== ecall
          |               |               |
    +-----+---------------+---------------+------+
    |              Nanokernel (S-mode)           |
    |  scheduling, IPC, sync, timers, interrupts |
    +--------------------------------------------+
    |              Task Manager                  |
    |  process mgr | memory mgr | path mgr       |
    +--------------------------------------------+
```

### Source Tree

```
kernel/                  Everything linked into the qrv-kernel binary
    arch/riscv/              RISC-V port (vectors, traps, SBI, context switch)
        startup/                 Arch-specific startup (head.S, startup_entry, mmu)
        include/                 CPU headers (context.h, cpu_paging.h, sbi.h)
        platform/                Platform-specific (qemu_virt/, unmatched/)
    startup/                 Arch-independent startup (hardware_init, smp)
    nano/                    Nanokernel core: IPC, threads, scheduler, timers
    kext/                    Kernel extensions (process, idle, bind)
    include/                 Kernel-internal headers

taskman/                 Task Manager (compiled as taskman.qkx)
    sys/                     System manager (main loop, ELF loader)
    proc/                    Process manager (spawn, wait, detach)
    mem/                     Memory manager (pageman, page tables, allocator)
    path/                    Path manager (/dev/*, /proc/*, named sems)
    include/                 Taskman-internal headers

include/                 User-space-visible headers (public ABI)
    sys/                     Public types, syspage, trace, dispatch
    pci/                     libpci public API
    hw/                      Hardware-discovery / hwinfo public API

lib/                     Userland libraries
    libc/                    C library (libc.qrl, ~250 objects)
    rtld/                    Dynamic linker (ld-qrv.so, from FreeBSD rtld-elf)
    libpci/                  PCI client library (talks to pci-server)
    libgpt/                  GUID Partition Table parser (used by devb-nvme)

servers/                 User-space system servers (resmgrs)
    pci/                     pci-server: PCIe enumeration + iATU + DW-MSI
                             (ecam.c, pci_dw_atu.c, pci_dwmsi.c, pci_msix.c, ...)
    slogger/                 System logger (/dev/slog, /dev/console)

userland/                User-space programs
    sh/                      mksh — primary interactive shell (no fork)
    esh/                     Embedded shell (rescue / scripts)
    getty/                   /sbin/getty — login banner + name reader
    login/                   /bin/login — passwd/shadow + crypt + setid
    devc-ser8250/            UART 8250 console driver (QEMU virt)
    devc-sersifive/          SiFive FU540/FU740 UART driver
    devb-virtio/             Virtio block driver
    devb-nvme/               NVMe driver (read-only; PCI + INTx + GPT)
    fs-qrv/                  qrvfs filesystem resmgr (read-only)
    lspci/                   PCI device lister
    mount/                   /bin/mount that spawns the right fs driver
    sloginfo/                Slogger consumer / log dump
    pipe/                    Named-pipe service
    pidin/                   Process/thread/IRQ inspector
    test/                    syscall_testing — 61-test conformance suite
                             (timers, sync, printf)
    utils/                   ls (with symlink targets), cat, shutdown,
                             syscmd, authtest, crypttest
    init                     /sbin/init — first-stage cpio init (mksh)
    sysinit/                 /usr/sbin/sysinit/levelN.sh — on-disk init
                             stages, editable without rebuilding cpio

host_tools/              Tools that run on the build host
    mkfs-qrv                 Format a partition or image as qrvfs
    treeqrvfs                Dump qrvfs contents (host-side debug)
    mkasmoff                 Generate asm-offset constants from C structs
    mkgpt.py                 Write a minimal GPT to an image (--qrv N flag)

scripts/                 Build / release / packaging scripts
    gen_patches.sh           Per-subsystem patch generator
    gen_placement.sh         Linker placement helpers
    gen_release.sh           Release tarball builder

boot/                    U-Boot boot scripts (boot.scr, boot-qrv.txt)
doc/
    tex/                     Porting Story + System Architecture (LaTeX)
    md/                      Design notes (qrvfs vs ext2, signal removal, …)
    old_qnx/                 QSSL internal docs preserved verbatim
    logs/                    Boot logs of milestones (u740_disk.log, …)

Licenses/                Apache-2.0, QNX QCL 2.0, xv6 MIT, BSD-3-Clause
```

### File Extensions

| Extension | Meaning |
|-----------|---------|
| `.qkx` | QRV kernel extension (taskman) |
| `.qrl` | QRV relocatable library (libc) |


## Building

### Prerequisites

- `riscv64-linux-gnu-gcc` (cross-compiler toolchain)
- `qemu-system-riscv64` (for testing)
- OpenSBI firmware binary (`fw_dynamic.bin`)
- Python 3 with `kconfiglib` (for `make menuconfig`)

### Build Commands

```bash
make                     # Build everything (kernel + taskman + libc + modpkg)
make startup             # Build kernel binary only
make -C kernel           # Compile kernel objects only
make menuconfig          # Configure via ncurses menu
make qemu                # Build and run in QEMU
make clean               # Clean all build artifacts
make distclean           # clean + remove fs.img and nvme.img
```

### Running in QEMU

```bash
./emu.sh                 # Run with default settings
./emu.sh -v              # Verbose (DEBUG level)
./emu.sh -vv             # Ultra-verbose (TRACE level)
./emu.sh -gdb            # Wait for GDB on port 1234
```

The emulator script launches `qemu-system-riscv64` with the virt machine,
4 CPUs, 256 MB RAM, OpenSBI firmware, and the CPIO module package as initrd.

### Build Output

```
kernel/arch/riscv/qrv-kernel             Kernel binary (ELF, statically linked)
taskman/taskman.qkx                      Task manager
lib/libc/libc.qrl                        C library (dynamic)
lib/rtld/ld-qrv.so                       Dynamic linker
lib/libpci/libpci.a                      PCI client library (static)
lib/libgpt/libgpt.a                      GPT parser (static)
servers/pci/pci-server                   PCIe enumeration / config server
servers/slogger/slogger                  System logger
userland/sh/mksh                         Primary interactive shell
userland/esh/esh                         Rescue shell
userland/getty/getty                     /sbin/getty (login banner + name)
userland/login/login                     /bin/login (passwd/shadow auth)
userland/utils/{ls,cat,shutdown,syscmd}  Coreutils + sysmgr helper
userland/devc-{ser8250,sersifive}        UART drivers
userland/devb-{virtio,nvme}              Block drivers
userland/fs-qrv/fs-qrv                   qrvfs resmgr
userland/{mount,lspci,sloginfo,pipe}/*   Mount, lspci, sloginfo, pipe svc
userland/pidin/pidin                     Process / thread / IRQ inspector
userland/test/syscall_testing            Conformance test suite (61 tests)
host_tools/{mkfs-qrv,treeqrvfs}          Host-side filesystem tools
modpkg.cpio                              Module package (CPIO archive,
                                         mounted at / by the kernel)
fs.img                                   qrvfs image (legacy virtio path)
nvme.img                                 NVMe backing (8 GPT partitions;
                                         p8 is /usr, mounted by /sbin/init)
```

### Build System Structure

The build is split into three cooperating Makefiles:

```
make (top-level Makefile)
  +-> make -C kernel/arch/riscv    (kernel/arch/riscv/Makefile)
  |     +-> compile kernel objects -> kernel/obj/
  |     +-> compile startup objects
  |     +-> compile arch objects
  |     +-> LINK all               -> kernel/arch/riscv/qrv-kernel
  +-> make -C taskman              (taskman/Makefile)
  +-> make -C lib/libc             (lib/libc/Makefile)
  +-> compile userland programs
  +-> pack into modpkg.cpio
```

The kernel object list lives in `kernel/objects.mk` and is included by both
`kernel/Makefile` (for compilation) and `arch/riscv/Makefile` (for linking).
To add a new kernel source file, add one entry to `objects.mk`.


## Key Kernel Subsystems

| Subsystem | Files |
|-----------|-------|
| Message passing | `ker_message.c`, `ker_fastmsg.c`, `nano_message.c` |
| Channels and connections | `ker_channel.c`, `ker_connect.c`, `nano_connect.c` |
| Threads and scheduling | `ker_thread.c`, `ker_sched.c`, `nano_sched.c` |
| Synchronization | `ker_sync.c`, `nano_sync.c` |
| Fault handling | `nano_fault.c` (signals removed) |
| Timers and clocks | `ker_timer.c`, `ker_clock.c` |
| Interrupts | `ker_interrupt.c`, `nano_interrupt.c` |
| Syscall dispatch | `ker_call_table.c`, `ker_ring0.c` |
| Object allocator | `nano_alloc.c`, `nano_object.c`, `nano_vector.c` |
| ELF loader | `modpkg_elf.c` |
| In-kernel linker | `kerlink.c` (ET_REL + ET_DYN), `ksymtab.c` |


## Coding Conventions

- **Type names**: `tName` pattern (`tThread`, `tProcess`, `tChannel`, `tConnect`, etc.)
- **Formatting**: K&R style, 4-space indentation (no tabs), 100 characters max per line
- **Assembly**: `.S` extension (C preprocessor), `cpu_` prefix for arch-portable interfaces
- **Unfinished work**: marked `NYI` or `TODO`
- **Compiler flags**: `-march=rv64g -mcmodel=medany -mno-relax -nostdinc -nostdlib -ffreestanding`
- **Dead code elimination**: `-ffunction-sections -fdata-sections` + `--gc-sections`


## Documentation

Living documentation under `doc/`:

- **`doc/tex/PortingStory/`** -- chapters chronicling the porting
  effort, with deep dives into the bugs that mattered:
  ch04 (the `aspaces_prp` / SATP drift hang and the `0x40116`
  `ra`-corruption family), ch06 (fs-qrv silent hang + shared
  kernel L2 prealloc), ch07 (sync_hash collision §7.1, PCIe
  INTx allocation §7.2, system-console `MsgRead` `EFAULT` §7.3)
- **`doc/tex/SysArch/`** -- system architecture from the
  user's perspective: ch02 (cross-address-space data transfer),
  ch05 (resource-manager paradigm + drivers), and others
- **`doc/md/`** -- design notes (qrvfs-vs-ext2 comparison,
  signal-subsystem removal plan, two-thread model, …)
- **`doc/logs/`** -- boot logs of milestones, e.g.
  `u740_disk.log` for the v0.25 hardware end-to-end
- **`doc/old_qnx/`** -- internal QSSL documents preserved from
  the original QNX source release: `Porting.txt`, `kernel.txt`,
  `MsgPassing.txt`, `Layout.txt`, `startup-layout.txt`


## License

Dual-licensed:

- **Apache License 2.0** -- for all new QRV code
- **QNX Community License 2.0** (BlackBerry) -- for code derived from the
  QNX 6.4 public sources (non-commercial and academic use)

See `Licenses/` for the full license texts.
