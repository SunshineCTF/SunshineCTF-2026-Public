#!/usr/bin/env bash
set -euo pipefail
challenge_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
disk=${1:-"$challenge_dir/build/GhostInTheThread.qcow2"}
port=${SUNCHAN_HTTP_PORT:-8080}
accel=tcg
if [[ -r /dev/kvm && -w /dev/kvm ]]; then accel=kvm; fi
echo "Board: http://127.0.0.1:$port/po/"
echo 'Changes are temporary. Exit QEMU with Ctrl-A, then X.'
exec qemu-system-x86_64 -machine pc -accel "$accel" -m 512 -smp 1 \
    -drive "file=$disk,format=qcow2,if=ide" -snapshot \
    -netdev "user,id=boardnet,restrict=on,hostfwd=tcp:127.0.0.1:$port-:80" \
    -device e1000,netdev=boardnet -nographic
