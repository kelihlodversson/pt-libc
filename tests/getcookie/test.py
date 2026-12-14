#!/usr/bin/env python3
"""Exercise native cookie lookup and the classic m68k fallback."""
from pathlib import Path
import os
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as directory:
    work = Path(directory)
    headers = work / "mint"
    headers.mkdir()
    (headers / "osbind.h").write_text("long Setexc(short, void (*)(void));\n")
    (work / "errno.h").write_text("#define ENOSYS 32\n")
    (headers / "cookie.h").write_bytes((root / "include/mint/cookie.h").read_bytes())
    (headers / "mintbind.h").write_text(
        "#define S_GETCOOKIE 8\nlong Ssystem(short, long, long *);\n")
    harness = work / "test.c"
    harness.write_text(r'''
#include <assert.h>
#include <stddef.h>
#include <mint/cookie.h>
static long status, stored;
static int calls, legacy_calls, legacy_available;
static long jar[] = {C_MiNT, 0x1234, 0, 2};
long Setexc(short vector, void (*handler)(void))
{
    assert(vector == 0x5a0 / 4 && handler == (void (*)(void))-1);
    legacy_calls++;
    return legacy_available ? (long)jar : -64;
}
long Ssystem(short mode, long tag, long *out)
{
    assert(mode == 8 && tag == C_MiNT && out != NULL);
    calls++;
    *out = stored;
    return status;
}
int main(void)
{
    long value;
    stored = 0x1234;
    assert(Getcookie(C_MiNT, &value) == C_FOUND && value == stored);
    stored = 0;
    assert(Getcookie(C_MiNT, &value) == C_FOUND && value == 0);
    stored = -1;
    assert(Getcookie(C_MiNT, &value) == C_FOUND && value == -1);
    assert(Getcookie(C_MiNT, NULL) == C_FOUND);
    status = -1;
    value = 42;
    assert(Getcookie(C_MiNT, &value) == C_NOTFOUND && value == 0);
    status = -32;
    value = 42;
    assert(Getcookie(C_MiNT, &value) == C_NOTFOUND && value == 0);
    assert(Getcookie(C_MiNT, NULL) == C_NOTFOUND);
    assert(calls == 7);
#ifdef TEST_LEGACY_FALLBACK
    assert(legacy_calls == 2);
    legacy_available = 1;
    assert(Getcookie(C_MiNT, &value) == C_FOUND && value == jar[1]);
    assert(legacy_calls == 3);
#else
    assert(legacy_calls == 0);
#endif
    return 0;
}
''')
    cc = shlex.split(os.environ.get("HOSTCC", "cc")) + [
        "-Wall", "-Wextra", "-Werror", "-I" + str(work),
    ]
    for arch in ("__arm__", "__x86_64__", "__m68k__"):
        # Select the guest binding only when compiling pt/libc. The harness
        # uses the host's system headers and must keep its native macros.
        obj = work / "getcook.o"
        subprocess.run(cc + ["-U__x86_64__", "-U__arm__", "-D__ptos__", "-D" + arch,
                             "-c", str(root / "sources/getcook.c"), "-o", str(obj)], check=True)
        executable = work / "test"
        flags = ["-DTEST_LEGACY_FALLBACK"] if arch == "__m68k__" else []
        subprocess.run(cc + flags + [str(obj), str(harness), "-o", str(executable)], check=True)
        subprocess.run([str(executable)], check=True)
print("Getcookie: native ARM, x32 and m68k passed")
