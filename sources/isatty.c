#include <mint/mintbind.h>
#include <mint/osbind.h>
#include <termios.h>
#include <unistd.h>
#include "tty_internal.h"

int isatty(__ptos_fd_t handle)
{
    struct termios term;
    long result = tty_control(handle, PTOS_TCGETS, (uintptr_t)&term);
    long pos;

    if (result >= 0)
        return 1;
    if (result == -ENOSYS || result == -ENOTTY) {
        /* Classic BIOS devices identify themselves by seeking to zero. */
        pos = Fseek(0, handle, SEEK_CUR);
        if (pos >= 0) {
            result = Fseek(1, handle, SEEK_SET);
            if (result >= 0)
                (void)Fseek(pos, handle, SEEK_SET);
            if (result == 0)
                return 1;
        } else {
            result = pos;
        }
    }
    errno = result == -EBADF ? EBADF : ENOTTY;
    return 0;
}
