#include <errno.h>
#include <mint/osbind.h>
#include <stdio.h>
#include <unistd.h>


off_t lseek(__ptos_fd_t fd, off_t offset, int whence)
{
    long result;

    if (whence < SEEK_SET || whence > SEEK_END) {
        errno = EINVAL;
        return -1;
    }
    result = Fseek(offset, fd, whence);
    if (result < 0) {
        errno = -result;
        return -1;
    }
    return result;
}
