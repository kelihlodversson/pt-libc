#ifndef _SYS_IOCTL_H
#define _SYS_IOCTL_H 1

#include <termios.h>
#include <mint/pty.h>

__BEGIN_DECLS

struct winsize {
    uint16_t ws_row, ws_col, ws_xpixel, ws_ypixel;
};

#define TIOCGWINSZ PTOS_TIOCGWINSZ
#define TIOCSWINSZ PTOS_TIOCSWINSZ
#define TIOCGPTN PTOS_TIOCGPTN
#define TIOCSPTLCK PTOS_TIOCSPTLCK
#define TIOCGPTLCK PTOS_TIOCGPTLCK
#define FIONREAD 0x4601u

int ioctl(__ptos_fd_t fd, unsigned long request, ...);
int tcgetwinsize(__ptos_fd_t fd, struct winsize *size);
int tcsetwinsize(__ptos_fd_t fd, const struct winsize *size);

__END_DECLS

#endif
