#include <fcntl.h>
#include <mint/osbind.h>
#include <mint/fopen.h>
#include <string.h>
#include "tty_internal.h"

#define PTMX_PATH "V:/dev/ptmx"
#define PTS_PREFIX "V:/dev/pts/"
#define PTY_NAME_SIZE (sizeof(PTS_PREFIX) + 10)

static long pty_number(__ptos_fd_t master, uint32_t *number)
{
    return tty_control(master, PTOS_TIOCGPTN, (uintptr_t)number);
}

__ptos_fd_t posix_openpt(int flags)
{
    uint32_t number;
    short mode = O_RDWR | O_DENYNONE;
    long fd, result;

    if ((flags & O_ACCMODE) != O_RDWR ||
        (flags & ~(O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC)))
        return tty_result(-EINVAL);
    if (flags & O_NONBLOCK)
        mode |= O_NONBLOCK;
    if (flags & O_CLOEXEC)
        mode |= FO_NOINHERIT;
    fd = Fopen(PTMX_PATH, mode);
    if (fd < 0)
        return tty_result(fd);
    result = pty_number(fd, &number);
    if (result < 0) {
        (void)Fclose(fd);
        return tty_result(result);
    }
    return fd;
}

int grantpt(__ptos_fd_t master)
{
    uint32_t number;

    /* Devfs assigns the slave's ownership when it creates the pair. */
    return tty_result(pty_number(master, &number));
}

int unlockpt(__ptos_fd_t master)
{
    int32_t locked = 0;

    return tty_result(tty_control(master, PTOS_TIOCSPTLCK, (uintptr_t)&locked));
}

static int pts_path(uint32_t number, char *buffer, size_t size)
{
    char digits[11];
    size_t length;

    ultoa(number, digits, 10);
    length = strlen(digits) + 1;
    if (size < sizeof(PTS_PREFIX) - 1 + length)
        return ERANGE;
    memcpy(buffer, PTS_PREFIX, sizeof(PTS_PREFIX) - 1);
    memcpy(buffer + sizeof(PTS_PREFIX) - 1, digits, length);
    return 0;
}

int ptsname_r(__ptos_fd_t master, char *buffer, size_t size)
{
    uint32_t number;
    long result;

    if (!buffer)
        return EFAULT;
    result = pty_number(master, &number);
    return result < 0 ? tty_error(result) : pts_path(number, buffer, size);
}

char *ptsname(__ptos_fd_t master)
{
    static char buffer[PTY_NAME_SIZE];
    int error = ptsname_r(master, buffer, sizeof(buffer));

    if (error) {
        errno = error;
        return NULL;
    }
    return buffer;
}

int ttyname_r(__ptos_fd_t fd, char *buffer, size_t size)
{
    struct ptos_pty_info info;
    long result;

    if (!buffer)
        return EFAULT;
    result = tty_control(fd, PTOS_TIOCGPTINFO, (uintptr_t)&info);
    if (result < 0)
        return tty_error(result);
    if (!(info.flags & PTOS_PTY_MASTER))
        return pts_path(info.number, buffer, size);
    if (size < sizeof(PTMX_PATH))
        return ERANGE;
    memcpy(buffer, PTMX_PATH, sizeof(PTMX_PATH));
    return 0;
}

char *ttyname(__ptos_fd_t fd)
{
    static char buffer[PTY_NAME_SIZE];
    int error = ttyname_r(fd, buffer, sizeof(buffer));

    if (error) {
        errno = error;
        return NULL;
    }
    return buffer;
}
