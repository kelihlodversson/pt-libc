#!/bin/sh
# Build the ELF TLS/thread/clock/filesystem probe against the staged pt/libc.
set -eu
prefix=${1:?compiler prefix}
stage=${2:?staged SDK prefix}
output=${3:?output executable}
link=${4:-static}
root=$(dirname "$0")
case "$("${prefix}gcc" -dumpmachine)" in
    m68k-unknown-ptos-prgelf) set -- -m68020 -msoft-float -mlra; arch=M68K; base=0x401000 ;;
    arm-unknown-ptos-elf) set -- -march=armv7-a -marm -mfloat-abi=hard -mfpu=vfp; arch=ARM; base=0x401000 ;;
    x86_64-unknown-ptos-elfx32) set -- -mx32; arch=X32; base=0x400000 ;;
    *) exit 2 ;;
esac
case "$link" in
    static) set -- "$@" -static -Wl,-q,-z,noseparate-code; libc="$stage/lib/libc.a" ;;
    shared) set -- "$@" -Wl,-rpath-link,"$stage/lib",--hash-style=sysv,-z,now,--dynamic-linker,"/GEMSYS/LIB/$arch/LD.SO"
            libc="$stage/lib/libc.so" ;;
    *) exit 2 ;;
esac
"${prefix}g++" "$@" -std=c++20 -O2 -ffreestanding -fno-pie -fno-exceptions -fuse-cxa-atexit \
    "-DPTLIBC_TEST_TLS_ALIGNMENT=${PTLIBC_TEST_TLS_ALIGNMENT:-64}" \
    -nostdlib -no-pie -I"$stage/include" -Wl,-e,_start,-z,max-page-size=4096,-Ttext-segment="$base" \
    "$stage/lib/elfcrt0.o" "$root/client.cc" "$libc" -lgcc -o "$output"

if [ "${PTLIBC_TEST_TLS_ALIGNMENT:-64}" = 4 ]; then
    # Guard the regression against changes in the compiler's TLS layout.
    tls=$("${prefix}readelf" -Wl "$output" | awk '$1 == "TLS" {print $3, $6, $NF}')
    set -- $tls
    test "$#" -eq 3
    mask=$(( $3 - 1 ))
    extent=$(( ($2 + ($1 & mask) + mask) & ~mask ))
    if [ "$(( extent % 16 ))" -eq 0 ]; then
        echo "The small TLS probe needs an ELF extent that is not 16-byte aligned" >&2
        exit 1
    fi
fi
