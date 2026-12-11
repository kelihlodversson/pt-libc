/* MiNT directory handles over native directory file descriptors. */
#include "cmpt_directory.h"
#include <mint/cmpt.h>
#include <errno.h>
#include <mint/atari_charset.h>
#include <string.h>

static long open_directory(const char *path, short mode, short flags)
{
    long fd;
    if (mode != 0 && mode != 1) return PTOS_DIR_ERANGE;
    fd = Fopen(path, FO_DIRECTORY | FO_NOINHERIT | flags | (mode ? FO_SHORTNAME : 0));
    if (fd < 0) return fd;
    return fd;
}

long cmpt_dopendir(const char *path, short mode)
{
    return open_directory(path, mode, 0);
}

long cmpt_dopendir_private(const char *path, short mode)
{
    return open_directory(path, mode, FO_CLOFORK);
}

long cmpt_drewinddir(long handle)
{
    long fd = __cmpt_directory_fd(handle);
    return fd < 0 ? fd : Fseek(0, fd, 0);
}

long cmpt_dclosedir(long handle)
{
    long fd = __cmpt_directory_fd(handle);
    return fd < 0 ? fd : Fclose(fd);
}

static int overlaps(const void *p, size_t n, const void *q, size_t m)
{
    uintptr_t a = (uintptr_t)p, b = (uintptr_t)q;
    return a <= b ? b - a < n : a - b < m;
}

/* A native short-name descriptor returns the provider's 8.3 spelling as
 * UTF-8. MiNT mode 1 expects the original Atari bytes. */
static long short_name(char *out, const unsigned char *p, unsigned bytes)
{
    unsigned used = 0;
    while (bytes) {
        unsigned c = *p++, count, i;
        bytes--;
        if (c >= 128) {
            if (c < 0xc2 || c >= 0xf0) return -EINVAL;
            count = c < 0xe0 ? 1 : 2;
            if (bytes < count) return -EINVAL;
            bytes -= count;
            c &= count == 1 ? 31 : 15;
            while (count--) {
                if ((*p & 0xc0) != 0x80) return -EINVAL;
                c = (c << 6) | (*p++ & 63);
            }
            for (i = 0; i < 128 && ptos_atari_high[i] != c; i++) {}
            if (i == 128) return -EINVAL;
            c = i + 128;
        }
        if (used == 12) return -EINVAL;
        out[used++] = c;
    }
    out[used] = 0;
    return used;
}

static long decode_entry(unsigned char *buf, long r, short size,
                         void *name, XATTR *attr, long *status)
{
    char shortbuf[13];
    const char *component;
    long length;
    struct ptos_dirent h;
    uint32_t index;
    unsigned prefix;
    if (r < (long)sizeof(h) || r > (long)PTOS_DENT_MAX) return -EINVAL;
    memcpy(&h, buf, sizeof(h));
    if (h.reclen != (uint32_t)r || sizeof(h) + h.namelen >= h.reclen ||
        buf[sizeof(h) + h.namelen]) return -EINVAL;
    component = (const char *)buf + sizeof(h);
    length = h.namelen;
    prefix = sizeof(index);
    if (h.flags & DENT_PRIMARY_SHORT) {
        length = short_name(shortbuf, buf + sizeof(h), h.namelen);
        if (length < 0) return length;
        component = shortbuf;
        prefix = 0;
    }
    if (prefix + length + 1U > (unsigned)size) return PTOS_DIR_ERANGE;
    if (attr) {
        struct ptos_dirstat st;
        long result;
        if (h.stat_offset < sizeof(h) + h.namelen + 1 || h.stat_offset > h.reclen ||
            sizeof(st) > h.reclen - h.stat_offset) return -EINVAL;
        memcpy(&st, buf + h.stat_offset, sizeof(st));
        result = st.status;
        if (!result) {
            XATTR x;
            memset(&x, 0, sizeof(x));
            x.st_mode = st.mode;
            x.st_ino = st.index;
            x.st_dev = st.dev;
            x.st_rdev = st.rdev;
            x.st_nlink = st.nlink;
            x.st_uid = st.uid;
            x.st_gid = st.gid;
            x.st_size = st.size;
            /* FreeMiNT getxattr expresses nblocks in filesystem blocks. */
            x.st_blocks = st.blksize < 512 ? st.blocks : st.blocks / (st.blksize >> 9);
            x.st_blksize = st.blksize;
            x.st_attr = st.attr;
            x.st_mtim.u.d.time = st.mtime;
            x.st_mtim.u.d.date = st.mtime >> 16;
            x.st_atim.u.d.time = st.atime;
            x.st_atim.u.d.date = st.atime >> 16;
            x.st_ctim.u.d.time = st.ctime;
            x.st_ctim.u.d.date = st.ctime >> 16;
            memcpy(attr, &x, sizeof(x));
        }
        memcpy(status, &result, sizeof(result));
    }
    index = h.ino;
    if (prefix) memcpy(name, &index, prefix);
    memcpy((char *)name + prefix, component, length + 1);
    return 0;
}

long __cmpt_read_entry(gemdos_fd_t fd, unsigned char *scratch,
                       short size, void *name, XATTR *attr, long *status)
{
    long r = Dreadents(fd, scratch, PTOS_DENT_MAX,
                       DENT_SINGLE | DENT_NAME_LIMIT(size) | (attr ? DENT_STAT : 0));
    if (r > 0) return decode_entry(scratch, r, size, name, attr, status);
    return r ? r : -ENMFILES;
}

/* The handler runs on the PRG stack. Give each active call its own buffer. */
static long read_cursor(short size, long handle, void *name, XATTR *attr, long *status)
{
    unsigned char *buf;
    long fd, address, r;
    if (size <= 0) return PTOS_DIR_ERANGE;
    if (!name) return -EFAULT;
    if (attr && (overlaps(name, size, attr, sizeof(*attr)) ||
                 overlaps(name, size, status, sizeof(*status)) ||
                 overlaps(attr, sizeof(*attr), status, sizeof(*status)))) return -EINVAL;
    fd = __cmpt_directory_fd(handle);
    if (fd < 0) return fd;
    address = Malloc(PTOS_DENT_MAX);
    if (address <= 0) return address ? address : -ENOMEM;
    buf = (unsigned char *)address;
    r = __cmpt_read_entry(fd, buf, size, name, attr, status);
    Mfree(buf);
    return r;
}

long cmpt_dreaddir(short size, long handle, void *name)
{
    return read_cursor(size, handle, name, 0, 0);
}

long cmpt_dxreaddir(short size, long handle, void *name, XATTR *attr, long *status)
{
    if (!attr || !status) return -EFAULT;
    return read_cursor(size, handle, name, attr, status);
}
