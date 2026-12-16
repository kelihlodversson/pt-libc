# pt/libc

pt/libc is a small C library for GEMDOS programs on m68k, ARM and x32. It provides C headers, the static and shared C libraries `libc.a` and `libc.so`, the pTOS compatibility library `libcmpt.so`, and the startup objects that connect a program's `main` to the operating system. It grew out of [FreeMiNT libcmini](https://github.com/freemint/libcmini) and supports both classic Atari software and [pTOS](https://github.com/kelihlodversson/pTOS).

If you are migrating from libcmini, change the archive name from `libcmini.a` to `libc.a` and the linker option from `-lcmini` to `-lc`. The maintained repository is [kelihlodversson/pt-libc](https://github.com/kelihlodversson/pt-libc). A shared `libc.so` is planned.

## Build prerequisites

Use **pTOS-toolchain** to build pt/libc. Install the SDK for your target, plus GNU Make and Python 3 with `kconfiglib`. The SDK supplies GCC and binutils. [pTOS-toolchain installation instructions](https://github.com/kelihlodversson/pTOS-toolchain#getting-started)

| pTOS target | Make preset | SDK compiler prefix (`CROSSPREFIX`) |
| --- | --- | --- |
| m68k | `mintelf_defconfig` | `m68k-unknown-ptos-prgelf-` |
| ARM, hard-float ABI | `ptos_arm_defconfig` | `arm-unknown-ptos-elf-` |
| x32, 32-bit pointers and longs in x86-64 mode | `ptos_x86_64_defconfig` | `x86_64-unknown-ptos-elfx32-` |

Pass the preset's SDK prefix as `CROSSPREFIX` on every Make command. Use a separate checkout for each target you build side by side because Make stores the active configuration and generated headers in the source tree.

## Build and link an x32 application

From a clean checkout, select x32 and stage the headers, libraries and startup objects locally.

```sh
cross=x86_64-unknown-ptos-elfx32-
"${cross}gcc" -dumpmachine
make CROSSPREFIX="$cross" ptos_x86_64_defconfig
make -j4 CROSSPREFIX="$cross" DESTDIR="$PWD/stage" install-include install-libs install-startup
```

Save this program as `hello.c`.

```c
#include <stdio.h>

int main(void)
{
    puts("Hello from pTOS");
    return 0;
}
```

Link the standard pTOS ELF startup object first, the application next, then the staged C library and GCC runtime.

```sh
"${cross}gcc" -mx32 -Os -ffreestanding -fno-pie -nostdlib -static -no-pie \
    -Istage/usr/include -Wl,-e,_start,-q,-z,max-page-size=4096,-z,noseparate-code \
    -Wl,-Ttext-segment=0x400000 \
    stage/usr/lib/elfcrt0.o hello.c -Lstage/usr/lib -lc -lgcc -o hello.elf
```

The result is a static pTOS x32 executable. To build for ARM or m68k, select its preset and compiler prefix from the table. Match the application's ABI to the chosen library variant.

## Native hosted runtime

On x32, ARM and m68k MMU kernels with the hosted runtime syscalls, pt/libc
provides the pthread subset needed by GCC gthread, native realtime and
monotonic clocks, and 64-bit file status. ELF executables can use compiler
TLS with link-time-resolved offsets. Compile with `-fuse-cxa-atexit` on SDKs
where it is disabled by default to register C++ thread-exit destructors.
Native pthreads retain a per-thread `errno` through the public header. The
global symbol remains available for legacy binaries.

`clock_gettime` uses the existing 32-bit `time_t` and reports overflow.
The native `Tclock_gettime64` binding returns the kernel's wider result.
Use `stat64`, `lstat64` and `fstat64` for wide file sizes and timestamps.
The historical `struct stat` layout remains available.

## Shared ELF libc

`make CROSSPREFIX="$cross" libc.so` builds the ELF shared C library and its dependency `libcmpt.so`. Install both with `make CROSSPREFIX="$cross" install-libs`. The loader searches the guest directory `/GEMSYS/LIB/<architecture>` for their SONAMEs. The installed `elfcrt0.o` supports static and dynamic linking.

For example, link an x32 application with the same staged SDK used above:

```sh
"${cross}gcc" -mx32 -Os -ffreestanding -fPIC -nostdlib -no-pie \
    -Istage/usr/include -Wl,-m,elf32_x86_64,-e,_start,--hash-style=sysv,-z,now \
    -Wl,-Ttext-segment=0x400000,--dynamic-linker,/GEMSYS/LIB/X32/LD.SO \
    stage/usr/lib/elfcrt0.o hello.c -Lstage/usr/lib -Wl,-rpath-link,stage/usr/lib -lc -lgcc -o hello.elf
```

| Build | Directory enumeration | Exec and spawn | Missing `Fpoll_time64` |
| --- | --- | --- | --- |
| m68k `libc.a`, including classic PRG | Try `Dreadents`, then MiNT directory handles, then classic DTA search on `EINVFN` | Try `Pexecve`, then `Pexec` on `EINVFN` | Return the syscall error |
| All ELF shared libraries and ARM/x32 archives | Buffered `Dreadents` on a directory fd | Native `Pexecve` | Return the syscall error |

The m68k shared libraries use 32-bit int. The default C ABI uses `libc.so` with `libcmpt.so`. Register-argument clients use `libcf.so` with `libcmptf.so` and the matching fastcall startup object. Build that pair with `make CROSSPREFIX="$cross" libcf.so` and link with `-lcf`. Both variants fit on the same guest volume. Compile m68k shared-library callers with `-msoft-float` to match their floating-point return convention. Both DSOs support CPUs without a coprocessor.

## Native file descriptors

pTOS GEMDOS bindings use signed 32-bit descriptor arguments and results.
Use `gemdos_fd_t` from `<mint/native_fd.h>` for raw descriptor arrays.
`Fpipe` and `Fsocketpair` fill two entries. Raw `SCM_RIGHTS` arrays also
use `gemdos_fd_t`. The usual POSIX wrappers retain 32-bit descriptors in
the short-int and fastcall multilibs. Rebuild pTOS applications with this
SDK and a kernel that implements the 32-bit GEMDOS entries.

Code implementing a TOS or FreeMiNT guest can define
`PTLIBC_LEGACY_GEMDOS_FDS` before including the raw trap bindings.
`Dreadents` and `Fpoll_time64` use the native layouts at their original
pTOS opcodes.

## Pseudoterminals and terminal controls

On pTOS with devfs, open a master with `posix_openpt(O_RDWR | O_NOCTTY)`,
then call `grantpt()` and `unlockpt()`. `ptsname_r()` gives the slave's
`V:/dev/pts/<number>` path for `open()`. Use `<fcntl.h>` for the open flags
and `<stdlib.h>` for the allocation and naming functions. The master can
also be opened with `O_NONBLOCK` or `O_CLOEXEC`.

`isatty()` recognizes PTYs through terminal controls and retains the BIOS
console probe used by classic TOS. `<termios.h>` provides attribute, raw
mode, speed, flush and drain functions. `<sys/ioctl.h>` provides window
size, PTY lock and queued-byte controls. `ttyname_r()` reports the path of
a live PTY endpoint on kernels with the PTY information ioctl.
Serial line signaling and controlling-terminal job control require kernel
support. The PTY stores speed settings as terminal attributes.

## Signals and interval timers

`<signal.h>` exposes the MiNT signal numbers, signal sets and dispositions.
Use `pthread_sigmask` to change the calling thread's mask and `kill` or
`raise` for process-directed delivery. The MiNT disposition syscall briefly
unblocks the installed signal before `sigaction` restores the caller's mask,
so an already pending signal can be delivered during installation. Custom
handlers require the native 32-bit signal argument ABI on m68k.

`<sys/time.h>` provides `getitimer` and `setitimer`. pTOS supports `ITIMER_REAL`
with `SIGALRM` delivery. Timer inputs round up to whole milliseconds for the
MiNT timer syscall.

## Userspace GEMDOS compatibility

The native pTOS SDK builds `libcmpt.so` for m68k (68020+, stack arguments and 32-bit int), ARM (A32 hard-float) and x32. To build just the shared object, select the preset above and run `make CROSSPREFIX="$cross" libcmpt.so`. The output is `build/cmpt/<compiler-target>/libcmpt.so`. The normal `install-libs` target stages it alongside `libc.a`. For a guest installation, place `LIBCMPT.SO` alongside `LD.SO` under `/GEMSYS/LIB/M68K`, `/GEMSYS/LIB/ARM` or `/GEMSYS/LIB/X32`, respectively.

Include `<mint/cmpt.h>` and link with `-lcmpt -lc` for the standard ABI. On m68k, programs compiled with `-mfastcall` use `-lcmptf -lcf` and the matching pt/libc startup object. Build the fastcall DSO with `make CROSSPREFIX="$cross" libcmptf.so`. The two variants export the same functions, with distinct ELF SONAMEs so both can be installed together in `/GEMSYS/LIB/M68K`. Either pair runs on a standard or fastcall kernel. Static clients also have these implementations in their multilib's `libc.a`. Functions use native C types and return GEMDOS results directly, including negative errors.

| Function | Contract |
| --- | --- |
| `cmpt_fsetdta`, `cmpt_fgetdta` | Set and read `p_dta` in the explicit, valid guest `BASEPAGE`. The setter stores the supplied pointer, including NULL. The launcher initializes the guest's default DTA. |
| `cmpt_dopendir`, `cmpt_dreaddir`, `cmpt_dxreaddir`, `cmpt_drewinddir`, `cmpt_dclosedir` | Historical MiNT directory tokens, modes, errors and XATTR layout. Cursor positions are independent after a private fork. |
| `cmpt_fsfirst`, `cmpt_fsnext` | Supply a caller-owned, zero-initialized `mint_dos_search` and a native `_DTA` result buffer. Searches use native directory handles and return GEMDOS 8.3 names. Maintain one cursor per search and serialize its use. |
| `cmpt_dta_first`, `cmpt_dta_next` | Use a zero-initialized `cmpt_search_set` per guest image to retain up to eight independent searches. A wildcard search writes an opaque reference into the DTA’s 21 reserved bytes. After a byte-for-byte copy, either DTA advances the same cursor. Only the selected DTA receives the new result. Exhaustion, replacement at the originating DTA, or slot eviction makes old copies return ENMFIL. |
| `cmpt_dopendir_private`, `cmpt_fsfirst_private`, `cmpt_dta_first_private` | Use these for emulator-owned handles or searches when a child starts with a fresh registry. They open the backing descriptor with `FO_CLOFORK` and `FO_NOINHERIT` in the same call. Read, rewind and close use the ordinary functions. |
| `cmpt_search_close` | Release an abandoned cursor on guest teardown. Replacing or exhausting a search also releases its directory handle. Closing an inactive cursor succeeds. |
| `cmpt_fpoll`, `cmpt_fselect` | Implement legacy poll and select through `Fpoll_time64`. A negative poll timeout or zero select timeout waits indefinitely. Select masks contain 32 bits and may alias. |

Native pTOS source bindings keep DTA selection and search filters in userspace. A private fork inherits both. A new shared-VM PROCESS receives its own record. Plain `CLONE_VM` inherits the selected address, while `CLONE_COPY_ALL_HANDLES` starts with a null selection. Both start with fresh searches. Threads within one PROCESS share the record.

OrthoTOS owns native m68k trap registration, argument decoding and legacy `Pexec`. ParaTOS owns emulated guest addresses and byte order. It can pass a native result buffer to the search functions and marshal its fields into the guest DTA. Loading `libcmpt.so` has no initialization or registration side effects.

## Configuration and installation

- Use `make CROSSPREFIX="$cross" menuconfig` after selecting a preset to adjust options such as `STDIO_MAP_NEWLINE` for DOS-style console line endings. The build also accepts flat Make variables such as `ONLY_68K=Y` and `VERBOSE=Y`.
- On m68k, `ONLY_68K=Y` builds the compiler's default variant. The full build can include CPU, ColdFire, soft-float, `-mshort` and `-mfastcall` variants supported by the toolchain. When linking against a staged installation, run the target GCC with the application's flags and `-print-multi-directory` to find the matching library subdirectory. For the m68k ELF toolchain, take the startup object from that subdirectory as well.
- The default installation prefix is `/usr/local/pt-libc/<compiler-target>`. Use `PREFIX=/your/path` for a custom prefix, or `DESTDIR=/your/stage` for a package tree with `usr/include` and `usr/lib`. Use one layout per invocation and pass the same target options used to build the library.
- The build also produces `libiiomini.a` for applications that use integer-only formatted output.

## Runtime conventions

### Program and accessory startup

For standard pTOS ELF entry, `elfcrt0.o` reads `argc`, `argv`, `envp` and the auxiliary vector from the initial stack. It gets the basepage from `AT_PTOS_BASEPAGE`. `AT_EXECFN` preserves the executable pathname even if the caller supplied a different `argv[0]`.

The same ELF binary can run as a program or a desk accessory. The launcher supplies `AT_PTOS_ENTRY_TYPE` (0x5006) with value 0 for a program or 1 for an accessory. A missing tag selects program startup. The CRT sets `_app` before application preinitializers, and both roles retain the initial vectors and loader finalizer. The startup object emits the pTOS entry note used by AES.

For legacy basepage entry, including m68k PRG files, use `crt0.o` or the minimal `minicrt0.o`. On x32 this convention passes the basepage in RDI and the program/accessory role in RSI. Both startup objects keep the pTOS-provided stack and apply a positive `_stksize` through `Psetlimit`.

### Launch and exit

`Pexecve(mode, path, argv, envp)` takes explicit, NULL-terminated argument and environment vectors. Mode 0 waits and returns the child's exit status, mode 100 returns its PID, and mode 200 replaces the caller. The POSIX `execve` wrapper uses mode 200 and reports failure with `-1` and `errno`.

`spawnve` in `<process.h>` accepts `P_WAIT`, `P_NOWAIT` and `P_OVERLAY` for these three modes. In the m68k archive, an `EINVFN` response selects historical `Pexec` with the same mode and extended `ARGV=` encoding. An empty argument uses the NULL-index extension. Inputs the legacy block cannot represent, including an empty argument vector, fail with `ERANGE`. On ARM and x32, the source-compatible `Pexec` wrapper translates pathname modes 0, 100 and 200 to vector calls. A NULL environment inherits `environ`. Staged basepage modes return `EINVFN`.

`exit` runs `atexit` callbacks in reverse registration order, runs the ELF loader finalizer if supplied, and calls `Ptermgrp` for process-wide termination. `EINVFN` or `EINVAL` selects legacy `Pterm`. An unexpected return enters a `Syield` loop. Callers that need thread-only exit in a managed process can use raw `Pterm`. Peers created with `CLONE_VM` share the callback list.

### Directory searches

On pTOS, `open(path, O_RDONLY | O_DIRECTORY)` and `Fopen(path, FO_DIRECTORY)` return a directory fd. `opendir` also sets close-on-exec. `readdir` reads batches with `Dreadents` and returns one UTF-8 name at a time. `rewinddir` resets the fd position and discards buffered records. After fork, the child inherits the current position and advances independently. Duplicated descriptors in each process still share a cursor. The m68k archive probes for the native syscall and uses MiNT directory handles or classic DTA searches on older systems. Kernel errors propagate through `errno`. The wire types and flags are in `<mint/dreadents.h>`.

On pTOS, the MiNT `Dopendir` result is the native directory fd zero-extended to a `LONG`. A closed descriptor number can be reused. Callers must coordinate reads, rewind and close with other users of that fd.

On native m68k, ARM and x32, legacy source can use `Fsfirst`/`Fsnext` through `<mint/osbind.h>`. Searches use the current DTA, return short aliases and DOS metadata, and release the handle on replacement or exhaustion. Emulators can explicitly own and close a search cursor through `<mint/dossearch.h>`.

## Testing and contributing

Run the hosted syscall and compatibility tests from the repository root.

```sh
for suite in dirent exit fpoll_time64 getcookie getcwd pexecve pty; do
    python3 "tests/$suite/test.py" || exit 1
done
```

Please use four spaces for indentation in new C code and remove trailing whitespace. See the [license](LICENSE.txt).
