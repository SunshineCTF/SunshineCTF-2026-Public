#!/usr/bin/env bash
set -euo pipefail

challenge_dir=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cache_dir=${SUNCHAN_CACHE_DIR:-"$challenge_dir/.cache"}
out_dir=${SUNCHAN_OUT_DIR:-"$challenge_dir/build"}
base_name=alpine-3.24.2-x86_64-cloudinit-r0.qcow2
base_url="https://dl-cdn.alpinelinux.org/alpine/v3.24/releases/cloud/$base_name"
base_hash=c9504d23613f304e0cfb6f5fec872e29e5a5a62e2bc64796daf19c14fdddaa87dc252912fd8bdd17f7b8ebf0cd03305e4075993d54de175e6028d6b50414c67f
build_timeout=${SUNCHAN_BUILD_TIMEOUT:-1800}

for tool in curl qemu-img qemu-system-x86_64 xorriso tar sha512sum sha256sum timeout python3; do
    command -v "$tool" >/dev/null || { echo "Missing host tool: $tool" >&2; exit 1; }
done
test -d "$challenge_dir/rootfs-overlay" || { echo 'Missing rootfs-overlay/' >&2; exit 1; }
test -f "$challenge_dir/src/www/index.php" || { echo 'Missing src/www/index.php' >&2; exit 1; }
test -f "$challenge_dir/author/generate-wal-evidence.py" || { echo 'Missing WAL evidence generator' >&2; exit 1; }
python3 "$challenge_dir/author/generate-wal-evidence.py"
mkdir -p "$cache_dir" "$out_dir"
work_dir=$(mktemp -d "$cache_dir/build.XXXXXXXX")
trap 'rm -rf -- "$work_dir"' EXIT

fetch() {
    local source=$1 destination=$2
    if [[ ! -f "$destination" ]]; then
        curl --fail --location --retry 3 --output "$destination.part" "$source"
        mv -- "$destination.part" "$destination"
    fi
}
fetch "$base_url" "$cache_dir/$base_name"
printf '%s  %s\n' "$base_hash" "$cache_dir/$base_name" | sha512sum --check --status

# Retain the immutable upstream image and build on an independent copy.
qemu-img convert -f qcow2 -O qcow2 "$cache_dir/$base_name" "$work_dir/disk.qcow2"
base_capacity=$(qemu-img info --output=json "$work_dir/disk.qcow2" | python3 -c 'import json,sys; print(json.load(sys.stdin)["virtual-size"])')
if (( base_capacity > 2147483648 )); then
    echo 'Upstream disk exceeds the 2 GiB target; refusing to shrink a filesystem.' >&2
    exit 1
fi
qemu-img resize "$work_dir/disk.qcow2" 2G

mkdir "$work_dir/seed"
tar --owner=0 --group=0 -C "$challenge_dir" -cf "$work_dir/seed/payload.tar" \
    rootfs-overlay src/www build-tools/provision.sh build-tools/nginx.conf build-tools/packages.txt
cat > "$work_dir/seed/meta-data" <<'EOF'
instance-id: sunchan-build
local-hostname: sunchan
EOF
cat > "$work_dir/seed/user-data" <<'EOF'
#!/bin/sh
set -eu
finish() {
    result=$?
    trap - EXIT
    if [ "$result" -eq 0 ]; then
        echo SUNCHAN_BUILD_OK > /dev/ttyS0
    else
        echo "SUNCHAN_BUILD_FAILED:$result" > /dev/ttyS0
    fi
    sync
    poweroff -f
}
trap finish EXIT
mkdir -p /mnt/sunchan-seed /tmp/sunchan-build
mount -o ro /dev/sr0 /mnt/sunchan-seed
tar -xpf /mnt/sunchan-seed/payload.tar -C /tmp/sunchan-build
sh /tmp/sunchan-build/build-tools/provision.sh > /dev/ttyS0 2>&1
umount /mnt/sunchan-seed
rm -rf /tmp/sunchan-build
EOF
xorriso -as mkisofs -quiet -volid cidata -joliet -rock -output "$work_dir/seed.iso" "$work_dir/seed"

accel=tcg
if [[ -r /dev/kvm && -w /dev/kvm ]]; then accel=kvm; fi
echo "Provisioning Alpine with $accel; serial output: $out_dir/build.log"
set +e
timeout --signal=TERM --kill-after=10 "$build_timeout" qemu-system-x86_64 \
    -machine pc -accel "$accel" -m 1024 -smp 1 \
    -drive "file=$work_dir/disk.qcow2,if=virtio,format=qcow2" \
    -drive "file=$work_dir/seed.iso,media=cdrom,readonly=on,format=raw" \
    -netdev user,id=buildnet -device virtio-net-pci,netdev=buildnet \
    -display none -monitor none -serial stdio -no-reboot \
    > "$out_dir/build.log" 2>&1
qemu_status=$?
set -e
if (( qemu_status != 0 )) || ! grep -q '^SUNCHAN_BUILD_OK' "$out_dir/build.log"; then
    tail -n 80 "$out_dir/build.log" >&2
    echo "Provisioning failed or timed out (QEMU status $qemu_status)." >&2
    exit 1
fi
qemu-img check "$work_dir/disk.qcow2"
qemu-img convert -f qcow2 -O raw "$work_dir/disk.qcow2" "$out_dir/GhostInTheThread.raw"
qemu-img convert -f qcow2 -O qcow2 -c "$work_dir/disk.qcow2" "$out_dir/GhostInTheThread.qcow2"
bash "$challenge_dir/build-tools/package-ova.sh" "$out_dir/GhostInTheThread.raw" "$out_dir"
{
    printf 'Base: %s\nSHA512: %s\n' "$base_url" "$base_hash"
    printf 'Payload SHA256: '
    sha256sum "$work_dir/seed/payload.tar" | awk '{print $1}'
    tr -d '\r' < "$out_dir/build.log" | sed -n '/^SUNCHAN_PACKAGES_BEGIN$/,/^SUNCHAN_PACKAGES_END$/p'
} > "$out_dir/build-inputs.txt"
if [[ ${SUNCHAN_KEEP_RAW:-0} != 1 ]]; then
    rm -- "$out_dir/GhostInTheThread.raw"
fi
echo "Created qcow2, VMDK and OVA in $out_dir (set SUNCHAN_KEEP_RAW=1 to retain raw disk)"
