#!/bin/sh
# Link the native signal and timer probe against the staged libc.
set -eu
prefix=${1:?compiler prefix}
stage=${2:?staged SDK prefix}
output=${3:?output executable}
case "$("${prefix}gcc" -dumpmachine)" in
    m68k-unknown-ptos-prgelf) set -- -m68020 -msoft-float -mlra; base=0x401000 ;;
    arm-unknown-ptos-elf) set -- -march=armv7-a -marm -mfloat-abi=hard -mfpu=vfp; base=0x401000 ;;
    x86_64-unknown-ptos-elfx32) set -- -mx32; base=0x400000 ;;
    *) exit 2 ;;
esac
"${prefix}gcc" "$@" -O2 -ffreestanding -fno-pie -nostdlib -no-pie -static \
    -I"$stage/include" -Wl,-q,-e,_start,-z,noseparate-code,-z,max-page-size=4096,-Ttext-segment="$base" \
    "$stage/lib/elfcrt0.o" "$(dirname "$0")/client.c" "$stage/lib/libc.a" -lgcc -o "$output"
