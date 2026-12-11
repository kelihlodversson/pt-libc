#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <mint/cmpt.h>
#include <mint/pinfo.h>
#include <dirent.h>
#include <errno.h>
#include <mint/mintbind.h>

int test_errno;
__ino_t __inode;
static _DTA original, *dta = &original;
static long open_error, opened, closed;
static int positions[64];
#define NATIVE_FD_BASE 65536L
static const char *expected_dir = ".";
static int deny_allocation, allocations, allocation_calls, entry_reads;

long Malloc(long size)
{
    allocation_calls++;
    if (deny_allocation) return 0;
    allocations++;
    return (long)malloc(size);
}

long Mfree(void *p)
{
    free(p);
    allocations--;
    return 0;
}

#if defined(__m68k__) && !defined(PTLIBC_SHARED)
_DTA *Fgetdta(void) { return dta; }
void Fsetdta(void *p) { dta = p; }
#else
static BASEPAGE bp;
BASEPAGE *_base = &bp;
long Pinfo(short op, void *buf, long size)
{
    struct pinfo_runtime *info = buf;
    assert(op == PINFO_RUNTIME_REGISTER && size == sizeof(*info));
    assert(info->image_base == (uint32_t)(uintptr_t)&bp && info->inherit_bytes > 0);
    info->override_address = 0;
    return 0;
}
#endif

long Dopendir(const char *p, short mode)
{
    assert(!strcmp(p, expected_dir) && (mode == 0 || mode == 1));
    if (open_error) return open_error;
    assert(opened < 63);
    positions[++opened] = 0;
    return opened;
}
long Dclosedir(long handle)
{
    assert(positions[handle] >= 0);
    positions[handle] = -1;
    closed++;
    return 0;
}
long Drewinddir(long handle) { positions[handle] = 0; return 0; }
long Dreaddir(short size, long handle, void *record)
{
    uint32_t index = 0x81234567;
    assert(size >= 12);
    if (positions[handle]++) return -ENMFILES;
    memcpy(record, &index, 4);
    strcpy((char *)record + 4, "One.txt");
    return 0;
}

#if defined(__m68k__) && !defined(PTLIBC_SHARED)
static int firsts;
int Dgetdrv(void) { return 2; }
long Dgetpath(char *out, short drive)
{
    assert(drive == 3); strcpy(out, "\\HERE"); return 0;
}
long Fsfirst(const char *path, short attr)
{
    assert(!strcmp(path, "C:\\HERE\\.\\*.*") && attr == 0x17 && dta != &original);
    firsts++;
    strcpy(dta->dta_name, "SHORT.TXT");
    return 0;
}
long Fsnext(void) { assert(dta != &original); return -ENMFILES; }
#endif
long Pgetpid(void) { return 77; }
long Dreadlabel(const char *p, char *out, short n)
{
    assert(!strcmp(p, ".") && n >= 5); strcpy(out, "DISK"); return 0;
}
static int short_mode[64];
static int expect_private;
long Fopen(const char *p, short mode)
{
    long fd;
    assert((mode & ~FO_SHORTNAME) == (FO_DIRECTORY | FO_NOINHERIT |
                                      (expect_private ? FO_CLOFORK : 0)));
    fd = Dopendir(p, !!(mode & FO_SHORTNAME));
    if (fd >= 0) {
        short_mode[fd] = !!(mode & FO_SHORTNAME);
        fd += NATIVE_FD_BASE;
    }
    return fd;
}
long Fclose(gemdos_fd_t fd)
{
    assert(fd > NATIVE_FD_BASE && fd < NATIVE_FD_BASE + 64);
    return Dclosedir(fd - NATIVE_FD_BASE);
}
long Fseek(long offset, gemdos_fd_t fd, short whence)
{
    assert(!offset && !whence);
    assert(fd > NATIVE_FD_BASE && fd < NATIVE_FD_BASE + 64);
    return Drewinddir(fd - NATIVE_FD_BASE);
}

static long cursor_record(long handle, void *buf)
{
    static const char *names[] = {"SUBDIR", "ONE.TXT", "TWO.TXT"};
    struct ptos_dirent h = {0};
    struct ptos_dirstat st = {0};
    unsigned char *out = (unsigned char *)buf;
    int pos;
    pos = positions[handle]++;
    if (pos == 3) return 0;
    h.namelen = strlen(names[pos]);
    h.stat_offset = 32;
    h.flags = DENT_STAT | (short_mode[handle] ? DENT_PRIMARY_SHORT : 0);
    h.reclen = h.stat_offset + sizeof(st);
    st.attr = pos ? FA_CHANGED : FA_DIR;
    st.size = 100 + pos;
    st.blksize = 4096;
    st.blocks = pos == 2 ? (UINT64_C(1) << 32) + 8 : 8;
    st.mtime = 0x58211234;
    memcpy(out, &h, sizeof(h));
    memcpy(out + sizeof(h), names[pos], h.namelen + 1);
    memcpy(out + h.stat_offset, &st, sizeof(st));
    return h.reclen;
}

long Dreadents(gemdos_fd_t fd, void *out, unsigned long size, unsigned long flags)
{
    struct ptos_dirent h = { .reclen = 32, .flags = DENT_INO, .ino = 0x81234567, .namelen = 7 };
    if (fd < 0) return open_error == -ENOSYS ? -ENOSYS : -EBADF;
    assert(fd > NATIVE_FD_BASE && fd < NATIVE_FD_BASE + 64);
    fd -= NATIVE_FD_BASE;
    if (flags & DENT_SINGLE) {
        entry_reads++;
        assert(fd > 0 && size == PTOS_DENT_MAX && (flags >> 16) >= 8);
        return cursor_record(fd, out);
    }
    assert(!flags && size >= 32);
    if (positions[fd]++) return 0;
    memcpy(out, &h, sizeof(h));
    memcpy((char *)out + sizeof(h), "One.txt", 8);
    return 32;
}



int main(void)
{
    Fsetdta(&original);
    DIR *dir = opendir(".");
    struct dirent *e;
    assert(dir && (e = readdir(dir)) && e->d_ino == 0x81234567 &&
           e->d_off == 1 && !strcmp(e->d_name, "One.txt"));
    errno = 99;
    assert(!readdir(dir) && errno == 99);
    rewinddir(dir);
    assert(readdir(dir)->d_off == 1 && !closedir(dir));
    open_error = -EACCES;
    assert(!opendir(".") && errno == EACCES);
    open_error = -ENOSYS;
#if defined(__m68k__) && !defined(PTLIBC_SHARED)
    dir = opendir(".");
    assert(dir && firsts == 1 && Fgetdta() == &original);
    assert(!strcmp(readdir(dir)->d_name, "SHORT.TXT") && !readdir(dir));
    rewinddir(dir);
    assert(firsts == 2 && readdir(dir)->d_off == 1 && !closedir(dir));
    assert(Fgetdta() == &original);
#else
    _DTA other = {0}, saved;
    assert(!opendir(".") && errno == ENOSYS);
    open_error = 0;
    assert(!Fsfirst("*.txt", 0) && !strcmp(dta->dta_name, "ONE.TXT"));
    assert(dta->dta_time == 0x1234 && dta->dta_date == 0x5821 && dta->dta_size == 101);
    Fsetdta(&other);
    assert(Fsnext() == -ENMFILES && !Fsfirst("t?o.txt", 0));
    assert(!strcmp(other.dta_name, "TWO.TXT"));
    assert(!Fsfirst("disk", FA_LABEL | FA_RDONLY) && other.dta_attribute == FA_LABEL);
    assert(Fsnext() == -ENMFILES);
    Fsetdta(&original);
    assert(!Fsnext() && !strcmp(original.dta_name, "TWO.TXT"));
    saved = original;
    assert(Fsnext() == -ENMFILES && !memcmp(&saved, &original, sizeof(saved)));
    assert(Fsfirst("NONE.TXT", 0) == -ENOENT && Fsnext() == -ENMFILES);
#endif
    {
        char name[16];
        long cursor, status;
        XATTR attr;
        open_error = 0;
        cursor = cmpt_dopendir(".", 1);
        assert(cursor >= 0);
        deny_allocation = 1;
        assert(cmpt_dreaddir(sizeof(name), cursor, name) == -ENOMEM);
        deny_allocation = 0;
        assert(!cmpt_dreaddir(sizeof(name), cursor, name) && !strcmp(name, "SUBDIR"));
        assert(!cmpt_dxreaddir(sizeof(name), cursor, name, &attr, &status));
        assert(!status && attr.st_blksize == 4096 && attr.st_blocks == 1);
        assert(!cmpt_dxreaddir(sizeof(name), cursor, name, &attr, &status));
        assert(!status && attr.st_blocks == (1L << 29) + 1);
        assert(!cmpt_dclosedir(cursor) && !allocations);
    }
    {
        BASEPAGE a = {0}, b = {0};
        _DTA one = {0}, two = {0};
        mint_dos_search first = {0}, second = {0};
        char directory[137], path[144];
        open_error = 0;
        cmpt_fsetdta(&a, &one);
        cmpt_fsetdta(&b, &two);
        assert(cmpt_fgetdta(&a) == &one && cmpt_fgetdta(&b) == &two);
        assert(Fgetdta() == &original);
        assert(!cmpt_fsfirst(&first, cmpt_fgetdta(&a), "*.TXT", 0));
        assert(!cmpt_fsfirst(&second, cmpt_fgetdta(&b), "*.TXT", 0));
        assert(!cmpt_fsnext(&first, &one));
        assert(!strcmp(one.dta_name, "TWO.TXT") && !strcmp(two.dta_name, "ONE.TXT"));
        assert(cmpt_fsnext(&first, &one) == -ENMFILES);
        cmpt_fsetdta(&a, NULL);
        assert(!cmpt_fgetdta(&a) && cmpt_fgetdta(&b) == &two);
        assert(!cmpt_search_close(&second) && !cmpt_search_close(&second));
        memset(path, 'x', 135);
        strcpy(path + 135, "/ONE.TXT");
        deny_allocation = 1;
        assert(cmpt_fsfirst(&first, &one, path, 0) == -ENOMEM);
        deny_allocation = 0;
        path[136] = 0;
        strcpy(directory, path);
        expected_dir = directory;
        strcpy(path + 136, "ONE.TXT");
        assert(!cmpt_fsfirst(&first, &one, path, 0));
        expected_dir = ".";
        assert(!allocations && !first.active);
    }
    {
        mint_dos_search scan = {0};
        _DTA result = {0}, saved;
        allocation_calls = entry_reads = 0;
        assert(!cmpt_fsfirst(&scan, &result, "T?O.TXT", 0));
        assert(!strcmp(result.dta_name, "TWO.TXT") && entry_reads == 3);
        assert(allocation_calls == 1 && !allocations);
        assert(!cmpt_fsfirst(&scan, &result, "O?E.TXT", 0));
        saved = result;
        allocation_calls = entry_reads = 0;
        assert(cmpt_fsnext(&scan, &result) == -ENMFILES);
        /* A skipped entry and EOF share scratch. */
        assert(entry_reads == 2 && allocation_calls == 1);
        assert(!allocations && !scan.active && !memcmp(&saved, &result, sizeof(saved)));
        deny_allocation = 1;
        assert(cmpt_fsfirst(&scan, &result, "*.TXT", 0) == -ENOMEM);
        deny_allocation = 0;
        assert(!scan.active && !memcmp(&saved, &result, sizeof(saved)));
    }
    {
        cmpt_search_set set = {0}, foreign = {0};
        _DTA a, b, stale;
        assert(!cmpt_dta_first(&set, &a, "*.*", FA_DIR));
        memcpy(&b, &a, sizeof(b));
        assert(cmpt_dta_next(&foreign, &b) == -ENMFILES);
        assert(!cmpt_dta_next(&set, &b) && !strcmp(b.dta_name, "ONE.TXT"));
        assert(!strcmp(a.dta_name, "SUBDIR"));
        assert(!cmpt_dta_next(&set, &a) && !strcmp(a.dta_name, "TWO.TXT"));
        assert(cmpt_dta_next(&set, &b) == -ENMFILES);
        assert(cmpt_dta_next(&set, &a) == -ENMFILES);
        stale = b;
        assert(!cmpt_dta_first(&set, &a, "*.TXT", 0));
        assert(cmpt_dta_next(&set, &stale) == -ENMFILES);
        b = a;
        assert(!cmpt_dta_first(&set, &b, "*.TXT", 0));
        assert(!cmpt_dta_next(&set, &a) && !strcmp(a.dta_name, "TWO.TXT"));
        assert(!cmpt_dta_next(&set, &b) && !strcmp(b.dta_name, "TWO.TXT"));
        assert(cmpt_dta_next(&set, &a) == -ENMFILES);
        assert(cmpt_dta_next(&set, &b) == -ENMFILES);
        memset(&set, 0, sizeof(set)); /* relaunch at the same address */
        assert(!cmpt_dta_first(&set, &a, "*.TXT", 0));
        assert(cmpt_dta_next(&set, &stale) == -ENMFILES);
        assert(!cmpt_dta_next(&set, &a) && cmpt_dta_next(&set, &a) == -ENMFILES);
    }
    {
        cmpt_search_set set = {0};
        _DTA buffers[9];
        int i;
        for (i = 0; i < 8; i++)
            assert(!cmpt_dta_first(&set, &buffers[i], "*.TXT", 0));
        assert(!cmpt_dta_next(&set, &buffers[0]));
        assert(!cmpt_dta_first(&set, &buffers[8], "*.TXT", 0));
        assert(cmpt_dta_next(&set, &buffers[1]) == -ENMFILES);
        for (i = 0; i < 9; i++)
            while (!cmpt_dta_next(&set, &buffers[i])) {}
    }
    {
        cmpt_search_set set = {0};
        _DTA d;
        expect_private = 1;
        assert(!cmpt_dta_first_private(&set, &d, "*.TXT", 0));
        expect_private = 0;
        assert(!cmpt_dta_next(&set, &d));
        assert(cmpt_dta_next(&set, &d) == -ENMFILES);
    }
    assert(opened == closed);
    return 0;
}
