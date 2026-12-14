#ifndef _TERMIOS_H
#define _TERMIOS_H 1

#include <features.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

__BEGIN_DECLS

typedef uint8_t cc_t;
typedef uint32_t speed_t;
typedef uint32_t tcflag_t;

#define VINTR    0
#define VQUIT    1
#define VERASE   2
#define VKILL    3
#define VEOF     4
#define VTIME    5
#define VMIN     6
#define VSTART   8
#define VSTOP    9
#define VSUSP   10
#define VEOL    11
#define NCCS    19

struct termios {
    tcflag_t c_iflag, c_oflag, c_cflag, c_lflag;
    cc_t c_line;
    cc_t c_cc[NCCS];
};

typedef char __ptos_termios_layout[sizeof(struct termios) == 36 &&
    offsetof(struct termios, c_cc) == 17 ? 1 : -1];

#define IGNBRK  0x0001u
#define BRKINT  0x0002u
#define IGNPAR  0x0004u
#define PARMRK  0x0008u
#define INPCK   0x0010u
#define ISTRIP  0x0020u
#define INLCR   0x0040u
#define IGNCR   0x0080u
#define ICRNL   0x0100u
#define IXON    0x0400u
#define IXANY   0x0800u
#define IXOFF   0x1000u

#define OPOST   0x0001u
#define ONLCR   0x0004u

#define CSIZE   0x0030u
#define CS5     0x0000u
#define CS6     0x0010u
#define CS7     0x0020u
#define CS8     0x0030u
#define CSTOPB  0x0040u
#define CREAD   0x0080u
#define PARENB  0x0100u
#define PARODD  0x0200u
#define HUPCL   0x0400u
#define CLOCAL  0x0800u

#define ISIG    0x0001u
#define ICANON  0x0002u
#define ECHO    0x0008u
#define ECHOE   0x0010u
#define ECHOK   0x0020u
#define ECHONL  0x0040u
#define NOFLSH  0x0080u
#define TOSTOP  0x0100u
#define IEXTEN  0x8000u

#define B0         0u
#define B50        1u
#define B75        2u
#define B110       3u
#define B134       4u
#define B150       5u
#define B200       6u
#define B300       7u
#define B600       8u
#define B1200      9u
#define B1800     10u
#define B2400     11u
#define B4800     12u
#define B9600     13u
#define B19200    14u
#define B38400    15u
#define B57600    0x1001u
#define B115200   0x1002u
#define B230400   0x1003u

#define TCSANOW    0
#define TCSADRAIN  1
#define TCSAFLUSH  2
#define TCIFLUSH   0
#define TCOFLUSH   1
#define TCIOFLUSH  2

int tcgetattr(__ptos_fd_t fd, struct termios *term);
int tcsetattr(__ptos_fd_t fd, int action, const struct termios *term);
int tcflush(__ptos_fd_t fd, int queue);
int tcdrain(__ptos_fd_t fd);
int tcsendbreak(__ptos_fd_t fd, int duration);
speed_t cfgetispeed(const struct termios *term);
speed_t cfgetospeed(const struct termios *term);
int cfsetispeed(struct termios *term, speed_t speed);
int cfsetospeed(struct termios *term, speed_t speed);
int cfsetspeed(struct termios *term, speed_t speed);
void cfmakeraw(struct termios *term);

__END_DECLS

#endif
