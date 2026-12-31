#!/bin/bash
# Calibrate FLAG_CBASE in main.c for the CURRENT build environment.
#
# The flag is scattered across the stack as 4-byte chunks. chunk k is written at
#   place_flag's buffer + (FLAG_CBASE - CHUNK_DEPTH[k])
# so that it lands exactly on cancel_plan's leaked int after the player builds
# CHUNK_DEPTH[k] bytes of stack via the menu loops. FLAG_CBASE = (baseline choice address)
# - (buffer base address); it depends on the compiler's stack frame sizes.
#
# IMPORTANT: this measures YOUR host's gcc. The real challenge is compiled by pwnmake inside
# an ubuntu:24.04 container, so this is only valid if your host toolchain matches it. On a
# different host (e.g. Debian) just trust the committed FLAG_CBASE and confirm by running the
# solver against `pwnmake docker-start`; only recalibrate in that same environment if you
# change the base image. (CHUNK_DEPTH[] does not need recalibration -- it's compiler-agnostic.)
#
# Requires: gcc, gdb.  Run from the challenge directory (needs flag.txt present).
set -e
cd "$(dirname "$0")"

TMP="$(mktemp -d)"; trap 'rm -rf "$TMP"' EXIT
BIN="$TMP/robocall_calib"
gcc -g -O0 -fno-stack-protector -o "$BIN" main.c

# baseline path to the leak with ZERO menu loops (choice_start)
printf '42\n1\n6\n2\np\na\nx\nz\nz\n' > "$TMP/in.txt"

CBASE=$(gdb -q -batch \
    -ex 'set pagination off' -ex 'set disable-randomization on' \
    -ex 'break place_flag' -ex "run < $TMP/in.txt > /dev/null" \
    -ex 'next 5' -ex 'set $bb = (long)&buffer' \
    -ex 'break cancel_plan' -ex 'continue' \
    -ex 'next 6' \
    -ex 'printf "CBASE %ld\n", ((long)&choice - $bb)' \
    "$BIN" </dev/null 2>/dev/null | awk '/^CBASE/{print $2}')

echo "Measured for this build:"
echo "  #define FLAG_CBASE $CBASE"
echo
echo "Paste that into the FLAG_CBASE #define near the top of main.c, then rebuild."
echo "(Ensure place_flag's buffer[] stays larger than FLAG_CBASE - min(CHUNK_DEPTH) + 4.)"
