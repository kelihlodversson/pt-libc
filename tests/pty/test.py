"""Exercise the POSIX terminal adapters with a modeled GEMDOS device."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as directory:
    build = Path(directory)
    (build / "mint").mkdir()
    (build / "sys").mkdir()
    for header in ("termios.h", "sys/ioctl.h"):
        (build / header).symlink_to(root / "include" / header)
    (build / "abi.h").write_text(
        "#include <stdint.h>\n"
        "typedef int32_t __ptos_fd_t;\n"
        "#define O_DENYNONE 0x40\n"
        "char *ultoa(unsigned long, char *, int);\n"
    )
    (build / "mint/ostruct.h").touch()
    (build / "mint/mintbind.h").write_text(
        "#define MINT_NATIVE_FDS 1\n"
        "long Fcntl(__ptos_fd_t, unsigned long, unsigned short);\n"
    )
    (build / "mint/osbind.h").write_text(
        "long Fopen(const char *, short);\nlong Fclose(__ptos_fd_t);\n"
        "long Fseek(long, __ptos_fd_t, short);\n"
    )
    program = build / "test"
    subprocess.run(
        [*shlex.split(os.getenv("HOSTCC", "cc")), "-Wall", "-Wextra", "-Werror",
         "-D_GNU_SOURCE", "-include", build / "abi.h", "-I", build,
         "-idirafter", root / "include", root / "sources/pty.c",
         root / "sources/termios.c", root / "sources/ioctl.c", root / "sources/isatty.c",
         root / "sources/lseek.c",
         root / "tests/pty/test.c", "-o", program],
        check=True,
    )
    subprocess.run([program], check=True)
