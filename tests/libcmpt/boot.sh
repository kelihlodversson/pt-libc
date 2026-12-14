#!/bin/sh
# Boot a disposable FAT volume with the linked client as the pTOS shell.
set -eu
arch=${1:?M68K, ARM or X32}
kernel=${2:?prepared pTOS kernel tree}
client=${3:?linked client}
shift 3
: "${1:?shared libraries for the client}"
work=$(mktemp -d)
stage="$work/root"
pid=
expected=${PTLIBC_BOOT_EXPECT:-libcmpt dynamic client: PASS}
failure=${PTLIBC_BOOT_FAILURE:-libcmpt failed:}
cleanup() {
    if [ -n "$pid" ]; then kill "$pid" 2>/dev/null || true; wait "$pid" 2>/dev/null || true; fi
    rm -rf "$work"
}
trap cleanup EXIT
mkdir -p "$stage/GEMSYS/LIB/$arch"
cp "$kernel/obj/ldso/ld.so" "$stage/GEMSYS/LIB/$arch/LD.SO"
cp "$@" "$stage/GEMSYS/LIB/$arch/"
cp "$client" "$stage/EMUCON.TOS"
touch "$stage/ONE.DAT" "$stage/TWO.DAT"
mkdir "$stage/BATCH"
for i in $(seq 1 64); do touch "$stage/BATCH/FILE$i.TXT"; done
case "$arch" in
    ARM|M68K)
        if [ "$arch" = ARM ]; then
            set -- qemu-system-arm -M virt,highmem=off -cpu cortex-a7 -kernel "$kernel/virt-arm.elf"
        else
            set -- qemu-system-m68k -M virt -cpu m68040 -kernel "$kernel/virt-m68k.elf"
        fi
        mkdir "$work/share"
        truncate -s 4294967419 "$work/share/sparse"
        ln "$work/share/sparse" "$work/share/hardlink"
        ln -s sparse "$work/share/link"
        touch "$work/share/mixed.txt" "$work/share/MIXED.TXT"
        set -- "$@" -fsdev "local,id=host0,path=$work/share,security_model=none" \
            -device virtio-9p-device,fsdev=host0,mount_tag=host
        set -- "$@" -m 128 -global virtio-mmio.force-legacy=false \
            -drive "if=none,id=disk,format=raw,file=$work/disk.img" -device virtio-blk-device,drive=disk
        ;;
    X32)
        firmware=${OVMF_DIR:-/usr/share/OVMF}
        mkdir -p "$stage/EFI/BOOT"
        cp "$kernel/pc-x86_64.efi" "$stage/EFI/BOOT/BOOTX64.EFI"
        cp "$firmware/OVMF_VARS_4M.fd" "$work/vars.fd"
        set -- qemu-system-x86_64 -machine pc -cpu qemu64,+pdpe1gb -m 256 \
            -drive "if=pflash,readonly=on,format=raw,file=$firmware/OVMF_CODE_4M.fd" \
            -drive "if=pflash,format=raw,file=$work/vars.fd" -drive "format=raw,file=$work/disk.img"
        ;;
    *) exit 2 ;;
esac
sh "$kernel/tools/mkhdisk.sh" "$work/disk.img" 16777216 "$stage"/*
if [ -n "${QEMU_DATA_DIR:-}" ]; then set -- "$@" -L "$QEMU_DATA_DIR"; fi
"$@" -nic none -display none -monitor none -serial "file:$work/serial" &
pid=$!
for i in $(seq 1 60); do
    if grep -F "$expected" "$work/serial" 2>/dev/null; then
        if [ -n "${PTLIBC_BOOT_EXPECT:-}" ]; then exit 0; fi
        grep -F 'Retired directory traps: PASS' "$work/serial"
        grep -F 'Legacy directory fork after first entry: PASS' "$work/serial"
        grep -F 'Dreadents independent fork cursor and Fdup aliases: PASS' "$work/serial"
        grep -F 'Dreadents flags' "$work/serial"
        exit 0
    fi
    grep -Fq "$failure" "$work/serial" 2>/dev/null && break
    kill -0 "$pid" 2>/dev/null || break
    sleep 1
done
cat "$work/serial" >&2
exit 1
