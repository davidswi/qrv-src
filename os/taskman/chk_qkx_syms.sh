#!/bin/bash
#
# Check unresolved symbols in taskman.qkx against the kernel binary.
#
# Default: show symbols that taskman needs but the kernel does NOT provide
#          (i.e. those that must come from libc.qrl).
#
# --by-kernel: show symbols that taskman needs AND the kernel DOES provide.
#
# Usage: ./chk_qkx_syms.sh [--by-kernel] [taskman.qkx] [qrv-kernel]
#

BY_KERNEL=0
if [ "$1" = "--by-kernel" ]; then
    BY_KERNEL=1
    shift
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
TOP_DIR="$(cd "$SCRIPT_DIR/.." && pwd)"

QKX="${1:-$SCRIPT_DIR/taskman.qkx}"
KERNEL="${2:-$TOP_DIR/kernel/arch/riscv/qrv-kernel}"
NM="${CROSS_COMPILE:-riscv64-linux-gnu-}nm"

if [ ! -f "$QKX" ]; then
    echo "error: $QKX not found" >&2
    exit 1
fi

if [ ! -f "$KERNEL" ]; then
    echo "error: $KERNEL not found" >&2
    exit 1
fi

# Get defined symbols from the kernel (global + local, just names)
kernel_syms=$($NM --defined-only "$KERNEL" 2>/dev/null | awk '{print $3}' | sort -u)

# Get undefined symbols from taskman.qkx
undef_syms=$($NM -u "$QKX" 2>/dev/null | awk '{print $2}' | sort -u)

echo "taskman.qkx: $(echo "$undef_syms" | grep -c .) undefined symbols"
echo "qrv-kernel:  $(echo "$kernel_syms" | grep -c .) defined symbols"

if [ "$BY_KERNEL" -eq 1 ]; then
    # Show symbols that taskman needs AND the kernel provides
    resolved=$(comm -12 <(echo "$undef_syms") <(echo "$kernel_syms"))
    count=$(echo "$resolved" | grep -c .)
    echo "resolved by kernel: $count"
    echo ""
    echo "$resolved"
else
    # Show symbols that taskman needs but the kernel does NOT provide
    unresolved=$(comm -23 <(echo "$undef_syms") <(echo "$kernel_syms"))
    count=$(echo "$unresolved" | grep -c .)
    echo "unresolved:  $count"
    echo ""
    echo "$unresolved"
fi
