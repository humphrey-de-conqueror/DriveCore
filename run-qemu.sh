#!/bin/sh
set -e

IMAGES_DIR="build/buildroot/output/images"

if [ ! -f "${IMAGES_DIR}/Image" ] || [ ! -f "${IMAGES_DIR}/rootfs.ext4" ]; then
    echo "ERROR: Build images not found in ${IMAGES_DIR}."
    echo "Run Buildroot build first."
    exit 1
fi

exec qemu-system-aarch64 \
    -M virt \
    -cpu cortex-a53 \
    -nographic \
    -smp 1 \
    -kernel "${IMAGES_DIR}/Image" \
    -append "rootwait root=/dev/vda console=ttyAMA0" \
    -netdev user,id=eth0,hostfwd=tcp::9000-:9000,hostfwd=tcp::10022-:22 \
    -device virtio-net-device,netdev=eth0 \
    -drive file="${IMAGES_DIR}/rootfs.ext4",if=none,format=raw,id=hd0 \
    -device virtio-blk-device,drive=hd0 \
    -device virtio-rng-pci
