#include <errno.h>
#include <limits.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <mint/mintbind.h>
#include "stat_native.h"

static int status(long result)
{
    if (result >= 0)
        return 0;
    errno = -result;
    return -1;
}

static uint32_t libc_mode(uint32_t wire)
{
    uint32_t permissions = wire & ~S_IFMT;
    switch (wire & S_IFMT) {
    case 0160000: return permissions | S_IFLNK;
    case 0120000: return permissions | S_IFIFO;
    case 0010000: return permissions | S_IFSOCK;
    default: return wire;
    }
}

static int stat_result(long result, const ptos_stat64 *wire, struct stat64 *out)
{
    if (result < 0)
        return status(result);
    *out = (struct stat64){
        .st_dev = wire->device, .st_ino = wire->inode, .st_rdev = wire->special_device,
        .st_mode = libc_mode(wire->mode), .st_nlink = wire->links,
        .st_uid = wire->uid, .st_gid = wire->gid, .st_size = wire->size,
        .st_blocks = wire->blocks, .st_blksize = wire->block_size,
        .st_atime = wire->access.seconds, .st_atime_nsec = wire->access.nanoseconds,
        .st_mtime = wire->modification.seconds, .st_mtime_nsec = wire->modification.nanoseconds,
        .st_ctime = wire->change.seconds, .st_ctime_nsec = wire->change.nanoseconds,
    };
    return 0;
}

static int path_stat(const char *path, short flag, struct stat64 *out)
{
    ptos_stat64 wire;
    long result;

    if (!path || !out)
        return status(-EFAULT);
    result = Fstat64(flag, path, &wire);
    return stat_result(result, &wire, out);
}

int stat64(const char *path, struct stat64 *out)
{
    return path_stat(path, 0, out);
}

int lstat64(const char *path, struct stat64 *out)
{
    return path_stat(path, 1, out);
}

int fstat64(__ptos_fd_t fd, struct stat64 *out)
{
    ptos_stat64 wire;
    long result;

    if (!out)
        return status(-EFAULT);
    result = Ffstat64(fd, &wire);
    return stat_result(result, &wire, out);
}

int __ptos_narrow_stat(const struct stat64 *wide, struct stat *out)
{
    if (!out)
        return status(-EFAULT);
    if (wide->st_size < 0 || (uint64_t)wide->st_size > SIZE_MAX ||
        wide->st_atime < LONG_MIN || wide->st_atime > LONG_MAX ||
        wide->st_mtime < LONG_MIN || wide->st_mtime > LONG_MAX ||
        wide->st_ctime < LONG_MIN || wide->st_ctime > LONG_MAX)
        return status(-EOVERFLOW);
    *out = (struct stat){
        .st_dev = wide->st_dev, .st_ino = wide->st_ino, .st_mode = wide->st_mode,
        .st_nlink = wide->st_nlink, .st_uid = wide->st_uid, .st_gid = wide->st_gid,
        .st_rdev = wide->st_rdev, .st_size = wide->st_size,
        .st_atime = wide->st_atime, .st_mtime = wide->st_mtime, .st_ctime = wide->st_ctime,
    };
    return 0;
}

int mkdir(const char *path, unsigned int mode)
{
    (void)mode; /* GEMDOS Dcreate obtains its permissions from the provider. */
    return status(Dcreate(path));
}

int rmdir(const char *path)
{
    return status(Ddelete(path));
}

int symlink(const char *target, const char *path)
{
    return status(Fsymlink(target, path));
}

ssize_t readlink(const char *path, char *out, size_t capacity)
{
    char target[1024];
    char *end;
    size_t bytes;

    if (!out)
        return status(-EFAULT);
    if (!capacity)
        return status(-EINVAL);
    if (status(Freadlink(sizeof(target), target, path)) < 0)
        return -1;
    end = memchr(target, '\0', sizeof(target));
    if (!end)
        return status(-EOVERFLOW);
    bytes = end - target;
    if (bytes > capacity)
        bytes = capacity;
    memcpy(out, target, bytes);
    return bytes;
}
