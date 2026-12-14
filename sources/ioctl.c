#include <limits.h>
#include <stdarg.h>
#include <sys/ioctl.h>
#include "tty_internal.h"

int tcgetwinsize(__ptos_fd_t fd, struct winsize *size)
{
    if (!size)
        return tty_result(-EFAULT);
    return tty_result(tty_control(fd, TIOCGWINSZ, (uintptr_t)size));
}

int tcsetwinsize(__ptos_fd_t fd, const struct winsize *size)
{
    if (!size)
        return tty_result(-EFAULT);
    return tty_result(tty_control(fd, TIOCSWINSZ, (uintptr_t)size));
}

int ioctl(__ptos_fd_t fd, unsigned long request, ...)
{
    va_list arguments;
    long result;

    va_start(arguments, request);
    switch (request) {
    case TIOCGWINSZ:
        result = tcgetwinsize(fd, va_arg(arguments, struct winsize *));
        break;
    case TIOCSWINSZ:
        result = tcsetwinsize(fd, va_arg(arguments, const struct winsize *));
        break;
    case TIOCGPTN: {
        unsigned int *number = va_arg(arguments, unsigned int *);
        uint32_t wire;

        result = number ? tty_control(fd, request, (uintptr_t)&wire) : -EFAULT;
        if (result >= 0) {
            if (wire > UINT_MAX)
                result = -EOVERFLOW;
            else
                *number = wire;
        }
        result = tty_result(result);
        break;
    }
    case TIOCGPTLCK:
    case TIOCSPTLCK:
    case FIONREAD: {
        int *value = va_arg(arguments, int *);
        int32_t wire = 0;

        if (value && request == TIOCSPTLCK)
            wire = *value;
        result = value ? tty_control(fd, request, (uintptr_t)&wire) : -EFAULT;
        if (result >= 0 && request != TIOCSPTLCK) {
            if (wire < INT_MIN || wire > INT_MAX)
                result = -EOVERFLOW;
            else
                *value = wire;
        }
        result = tty_result(result);
        break;
    }
    default:
        result = tty_result(-ENOTTY);
        break;
    }
    va_end(arguments);
    return result;
}
