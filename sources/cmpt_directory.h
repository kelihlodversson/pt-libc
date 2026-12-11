/* Internal helpers for a serialized directory scan. The caller owns scratch. */
#ifndef CMPT_DIRECTORY_H
#define CMPT_DIRECTORY_H

#include <mint/mintbind.h>
#include <errno.h>

/* A malformed LONG must never narrow to an unrelated fd or BIOS device. */
static inline gemdos_fd_t __cmpt_directory_fd(long handle)
{
    return (unsigned long)handle <= INT32_MAX ? (gemdos_fd_t)handle : -EBADF;
}

long __cmpt_read_entry(gemdos_fd_t fd, unsigned char *scratch,
                       short size, void *name, XATTR *attr, long *status);

#endif
