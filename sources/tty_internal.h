#ifndef PTLIBC_TTY_INTERNAL_H
#define PTLIBC_TTY_INTERNAL_H 1

#include <errno.h>
#include <mint/mintbind.h>
#include <mint/pty.h>

static inline long tty_control(__ptos_fd_t fd, unsigned short request, unsigned long argument)
{
#if MINT_NATIVE_FDS
    return Fcntl(fd, argument, request);
#else
    (void)fd;
    (void)request;
    (void)argument;
    return -ENOSYS;
#endif
}

static inline int tty_error(long result)
{
    return result == -ENOSYS ? ENOTTY : (int)-result;
}

static inline int tty_result(long result)
{
    if (result >= 0)
        return 0;
    errno = tty_error(result);
    return -1;
}

#endif
