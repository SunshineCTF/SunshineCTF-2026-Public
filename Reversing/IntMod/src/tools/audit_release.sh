#!/usr/bin/env bash

set -eu

if [ "$#" -ne 3 ]; then
    echo "usage: $0 RELEASE_BINARY AUTHOR_FLAG RELEASE_ARCHIVE" >&2
    exit 2
fi

binary=$1
flag_file=$2
archive=$3

fail()
{
    echo "release audit failed: $1" >&2
    exit 1
}

expect_output()
{
    expected=$1
    actual=$2

    [ "$actual" = "$expected" ] || fail "expected '$expected', got '$actual'"
}

[ -x "$binary" ] || fail "release binary is not executable"
[ -f "$flag_file" ] || fail "author flag is unavailable"
[ -f "$archive" ] || fail "release archive is unavailable"

export LC_ALL=C
flag=$(sed -n '1p' "$flag_file")
[ "${#flag}" -eq 33 ] || fail "author flag must be exactly 33 bytes"

if ! readelf -hW "$binary" | grep -q \
    'Machine:.*Advanced Micro Devices X86-64'; then
    fail "release binary is not a Linux x86-64 ELF"
fi
if readelf -SW "$binary" | grep -Eq \
    '[[:space:]]\.(symtab|strtab)[[:space:]]'; then
    fail "release ELF still contains a static symbol or string table"
fi

if grep -a -F -f "$flag_file" "$binary" >/dev/null; then
    fail "plaintext flag occurs in the ELF image"
fi
if strings -a "$binary" | grep -F -f "$flag_file" >/dev/null; then
    fail "plaintext flag is visible to strings"
fi
if readelf -Ws "$binary" | grep -E \
    'intmod_(arx_apply|arx_round_spec|program_build_validator|author_)' \
    >/dev/null; then
    fail "author-only implementation is linked into the runtime"
fi
if strings -a "$binary" | grep -E \
    '(^|/)(author|generated|solve|src|tests|tools)/' >/dev/null; then
    fail "release ELF contains a repository source path"
fi

expect_output "Correct" "$(printf '%s\n' "$flag" | "$binary")"
expect_output "Nope" "$(printf 'short\n' | "$binary")"
expect_output "Nope" "$(printf 'X%s\n' "${flag#?}" | "$binary")"
expect_output "Nope" "$(printf '%s-extra\n' "$flag" | "$binary")"
expect_output "Nope" "$("$binary" </dev/null)"

bundle_name=intmod-bsides-orlando-2026
archive_entries=$(tar -tzf "$archive")
expected_entries=$(printf '%s\n%s' \
    "$bundle_name/README.txt" \
    "$bundle_name/intmod")
[ "$archive_entries" = "$expected_entries" ] || \
    fail "release archive contains unexpected files"

audit_tmp=$(mktemp -d)
trap 'rm -rf -- "$audit_tmp"' EXIT HUP INT TERM
tar -xzf "$archive" -C "$audit_tmp"
bundled_binary=$audit_tmp/$bundle_name/intmod
[ -x "$bundled_binary" ] || fail "bundled challenge is not executable"
cmp -s "$binary" "$bundled_binary" || \
    fail "bundled challenge differs from the audited ELF"
grep -q 'Linux x86-64' "$audit_tmp/$bundle_name/README.txt" || \
    fail "release README does not document the target platform"

echo "Milestone 9 release audit passed"
