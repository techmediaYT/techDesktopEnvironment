#!/usr/bin/env bash
# Bake a ready-to-boot techDE guest disk in CI so the tablet never installs/compiles anything.
#   bake-guest.sh <ubuntu-cloudimg.img> <out.qcow2>
# 1. boots the cloud image once with preview/android/user-data (installs + builds + slims, then powers off)
# 2. recompresses the disk (only used blocks, zlib clusters readable by Limbo's QEMU 5.1)
# 3. boots the result with NO seed and requires the in-guest self-test to print TECHDE-READY
set -euo pipefail
base=$1; out=$2
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

if [ -w /dev/kvm ]; then accel=kvm; cpu=host; bake_to=14400; test_to=600
else accel=tcg; cpu=max; bake_to=19800; test_to=3000; fi
echo "Accelerator: $accel"

common=(-machine "q35,accel=$accel" -cpu "$cpu" -rtc base=utc -display none -monitor none
        -netdev user,id=net0 -device virtio-net-pci,netdev=net0)

qemu-img convert -O qcow2 "$base" "$work/disk.qcow2"
qemu-img resize "$work/disk.qcow2" 24G
cloud-localds "$work/seed.iso" "$here/user-data" "$here/meta-data"

echo "== Pass 1: provisioning (install, build, slim)"
timeout "$bake_to" qemu-system-x86_64 "${common[@]}" -smp 4 -m 6144 \
  -drive if=none,id=osdisk,format=qcow2,file="$work/disk.qcow2",discard=unmap \
  -device virtio-blk-pci,drive=osdisk \
  -drive if=none,id=cidata,media=cdrom,format=raw,readonly=on,file="$work/seed.iso" \
  -device ide-cd,drive=cidata -serial file:"$work/bake-serial.log" || {
    echo "Provisioning VM failed or timed out"; tail -n 60 "$work/bake-serial.log" || true; exit 1; }
tail -n 15 "$work/bake-serial.log" || true

echo "== Compressing"
qemu-img convert -O qcow2 -c "$work/disk.qcow2" "$out"
ls -l "$out"

echo "== Pass 2: boot the baked image without a seed (self-test)"
: > "$work/test-serial.log"
start=$(date +%s)
qemu-system-x86_64 "${common[@]}" -smp 2 -m 2048 -snapshot \
  -drive if=none,id=osdisk,format=qcow2,file="$out" -device virtio-blk-pci,drive=osdisk \
  -serial file:"$work/test-serial.log" & qpid=$!
verdict=""
while [ $(( $(date +%s) - start )) -lt "$test_to" ]; do
  if grep -q 'TECHDE-READY' "$work/test-serial.log"; then verdict=ok; break; fi
  if grep -q 'TECHDE-BROKEN' "$work/test-serial.log"; then verdict=broken; break; fi
  kill -0 $qpid 2>/dev/null || break
  sleep 5
done
kill $qpid 2>/dev/null || true; wait $qpid 2>/dev/null || true
echo "Boot-to-ready time on $accel: $(( $(date +%s) - start ))s"
grep -E 'TECHDE-' "$work/test-serial.log" || true
if [ "$verdict" != ok ]; then
  echo "Self-test failed (verdict='${verdict:-timeout}'). Serial tail:"; tail -n 60 "$work/test-serial.log"; exit 1
fi
