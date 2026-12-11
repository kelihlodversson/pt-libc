"""Exercise both pt/libc directory implementations with modeled GEMDOS calls."""
import os
from pathlib import Path
import shlex
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    (work / "mint").mkdir()
    (work / "bits").mkdir()
    (work / "bits/dirent.h").symlink_to(root / "include/bits/dirent.h")
    for header in ("dreadents.h", "fopen.h", "basepage.h", "dossearch.h", "cmpt.h",
                   "native_fd.h", "poll.h", "pinfo.h", "runtime_context.h"):
        (work / "mint" / header).symlink_to(root / "include/mint" / header)
    (work / "mint/ostruct.h").write_text("""
#pragma once
#include <mint/basepage.h>
#define __CDECL
typedef struct { char dta_buf[21], dta_attribute; unsigned short dta_time,
    dta_date; long dta_size; char dta_name[14]; } _DTA;
#define FA_LABEL 8
#define FA_DIR 16
#define FA_CHANGED 32
#define FA_RDONLY 1
""")
    (work / "dirent.h").write_text("""
#pragma once
#include <sys/types.h>
#define _SYS_DIRENT_H 1
#include <bits/dirent.h>
#define d_ino d_fileno
typedef struct __dirstream DIR;
DIR *opendir(const char *);
struct dirent *readdir(DIR *);
void rewinddir(DIR *);
int closedir(DIR *);
""")
    (work / "errno.h").write_text((root / "include/errno.h").read_text().replace(
        "extern int errno;", "extern int test_errno;\n#define errno test_errno"))
    (work / "mint/mintbind.h").write_text("""
#pragma once
#include <mint/ostruct.h>
#include <mint/dreadents.h>
#include <mint/native_fd.h>
typedef struct xattr { int st_attr, st_mode, st_dev, st_rdev, st_uid, st_gid, st_nlink;
    long st_ino, st_size, st_blksize, st_blocks;
    struct { union { struct { unsigned short time, date; } d; } u; } st_mtim, st_atim, st_ctim;
} XATTR;
long Fsfirst(const char *, short); long Fsnext(void);
_DTA *Fgetdta(void); void Fsetdta(void *);
long Pinfo(short, void *, long); int Dgetdrv(void);
long Dgetpath(char *, short); long Pgetpid(void);
long Dreadents(gemdos_fd_t, void *, unsigned long, unsigned long);
long Fopen(const char *, short); long Fclose(gemdos_fd_t); long Fseek(long, gemdos_fd_t, short);
long Dopendir(const char *, short); long Dreaddir(short, long, void *);
long Drewinddir(long); long Dclosedir(long);
long Dxreaddir(short, long, char *, XATTR *, long *);
long Dreadlabel(const char *, char *, short);
long Malloc(long); long Mfree(void *);
""")
    (work / "mint/atari_charset.h").write_bytes((root / "include/mint/atari_charset.h").read_bytes())
    for flags, classic in (([], False), (["-D__m68k__"], True),
                           (["-D__m68k__", "-DPTLIBC_SHARED"], False)):
        sources = ["opendir", "readdir", "rewinddi", "closedir", "dossearch", "cmpt_directory", "cmpt_search", "cmpt_search_set", "cmpt_dta"]
        if not classic:
            sources += ["fsfirst"]
        # Keep sanitizer/runtime directory access on the host C library.
        flags += [f"-D{name}=test_{name}" for name in
                  ("opendir", "readdir", "rewinddir", "closedir")]
        exe = work / "test"
        subprocess.run([*shlex.split(os.environ.get("HOSTCC", "cc")), "-std=gnu99",
                        "-O2", "-Wall", "-Wextra", "-Werror", *flags, "-I", tmp,
                        *(root / f"sources/{name}.c" for name in sources),
                        root / "tests/dirent/search.c", "-o", exe], check=True)
        subprocess.run([exe], check=True)
print("Directory handles, m68k legacy fallback and DTA compatibility: PASS")
