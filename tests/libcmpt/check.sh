#!/bin/sh
# Verify the installed DSO and build a real consumer against the public header.
set -eu
prefix=${1:?compiler prefix}
stage=${2:?staged SDK prefix}
output=${3:?output executable}
abi=${4:-standard}
case "$("${prefix}gcc" -dumpmachine)" in
    m68k-unknown-ptos-prgelf) set -- -m68020 -msoft-float -mlra; arch=M68K; base=0x401000 ;;
    arm-unknown-ptos-elf) set -- -march=armv6k -marm -mfloat-abi=hard -mfpu=vfp; arch=ARM; base=0x401000 ;;
    x86_64-unknown-ptos-elfx32) set -- -mx32 -Wl,-m,elf32_x86_64; arch=X32; base=0x400000 ;;
    *) exit 2 ;;
esac
libdir="$stage/lib"
name=cmpt
case "$abi" in
    standard) ;;
    fastcall)
        test "$arch" = M68K
        set -- "$@" -mfastcall
        libdir="$libdir/$("${prefix}gcc" "$@" -print-multi-directory)"
        name=cmptf
        ;;
    *) echo "Unknown userspace ABI: $abi" >&2; exit 2 ;;
esac
so="$stage/lib/lib$name.so"
expected='cmpt_dclosedir cmpt_dopendir cmpt_dopendir_private cmpt_dreaddir cmpt_drewinddir cmpt_dta_first cmpt_dta_first_private cmpt_dta_next cmpt_dxreaddir cmpt_fgetdta cmpt_fpoll cmpt_fselect cmpt_fsetdta cmpt_fsfirst cmpt_fsfirst_private cmpt_fsnext cmpt_search_close'
symbols=$("${prefix}nm" -D --defined-only --format=posix "$so" | awk '{print $1}' | LC_ALL=C sort)
test "$symbols" = "$(printf '%s\n' $expected)"
test -z "$("${prefix}nm" -Du "$so")"
dynamic=$("${prefix}readelf" -dW "$so")
echo "$dynamic" | grep -F '(SONAME)' | grep -F "[lib$name.so]"
if echo "$dynamic" | grep -E '\((NEEDED|INIT|INIT_ARRAY|TEXTREL)\)'; then exit 1; fi

cname=libc.so
if [ "$abi" = fastcall ]; then cname=libcf.so; fi
libc="$stage/lib/$cname"
cdynamic=$("${prefix}readelf" -dW "$libc")
echo "$cdynamic" | grep -F '(SONAME)' | grep -F "[$cname]"
echo "$cdynamic" | grep -F '(NEEDED)' | grep -F "[lib$name.so]"
if echo "$cdynamic" | grep -F '(TEXTREL)'; then exit 1; fi

set -- "$@" -Os -ffreestanding -fPIC -nostdlib -no-pie \
    -I"$stage/include" -Wl,--hash-style=sysv,-z,now,-e,_start,-Ttext-segment="$base" \
    -Wl,--dynamic-linker,"/GEMSYS/LIB/$arch/LD.SO",--build-id=none,-z,max-page-size=4096 \
    "$libdir/elfcrt0.o" "$(dirname "$0")/client.c" "$so"
"${prefix}gcc" "$@" "$libdir/libc.a" -lgcc -o "$output"
"${prefix}readelf" -dW "$output" | grep -F '(NEEDED)' | grep -F "[lib$name.so]"
imports=$("${prefix}nm" -Du --format=posix "$output" | awk '{print $1}' | LC_ALL=C sort)
test "$imports" = "$symbols"

"${prefix}gcc" -DTEST_SHARED_LIBC "$@" "$libc" -lgcc -o "$output.shared"
"${prefix}readelf" -dW "$output.shared" | grep -F '(NEEDED)' | grep -F "[$cname]"
for symbol in __libc_start_main opendir readdir spawnve __errno_location; do
    "${prefix}nm" -Du "$output.shared" | grep -w "$symbol"
done
# The data symbol is also part of the unthreaded legacy ABI.
"${prefix}nm" -D --defined-only "$libc" | grep -w errno
