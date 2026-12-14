#include <termios.h>
#include "tty_internal.h"

#define CBAUD_MASK UINT32_C(0x100f)
#define INPUT_SPEED_SHIFT 16

int tcgetattr(__ptos_fd_t fd, struct termios *term)
{
    if (!term)
        return tty_result(-EFAULT);
    return tty_result(tty_control(fd, PTOS_TCGETS, (uintptr_t)term));
}

int tcsetattr(__ptos_fd_t fd, int action, const struct termios *term)
{
    static const unsigned short commands[] = { PTOS_TCSETS, PTOS_TCSETSW, PTOS_TCSETSF };

    if (action < TCSANOW || action > TCSAFLUSH)
        return tty_result(-EINVAL);
    if (!term)
        return tty_result(-EFAULT);
    return tty_result(tty_control(fd, commands[action], (uintptr_t)term));
}

int tcflush(__ptos_fd_t fd, int queue)
{
    if (queue < TCIFLUSH || queue > TCIOFLUSH)
        return tty_result(-EINVAL);
    return tty_result(tty_control(fd, PTOS_TCFLSH, queue));
}

int tcdrain(__ptos_fd_t fd)
{
    return tty_result(tty_control(fd, PTOS_TCSBRK, 1));
}

int tcsendbreak(__ptos_fd_t fd, int duration)
{
    /* A pseudoterminal has no serial line on which to send a break. */
    (void)duration;
    return tty_result(tty_control(fd, PTOS_TCSBRK, 0));
}

speed_t cfgetospeed(const struct termios *term)
{
    return term->c_cflag & CBAUD_MASK;
}

speed_t cfgetispeed(const struct termios *term)
{
    speed_t speed = (term->c_cflag >> INPUT_SPEED_SHIFT) & CBAUD_MASK;

    return speed ? speed : cfgetospeed(term);
}

static int valid_speed(speed_t speed)
{
    return speed <= B38400 || (speed >= B57600 && speed <= B230400);
}

int cfsetospeed(struct termios *term, speed_t speed)
{
    if (!valid_speed(speed))
        return tty_result(-EINVAL);
    term->c_cflag = (term->c_cflag & ~CBAUD_MASK) | speed;
    return 0;
}

int cfsetispeed(struct termios *term, speed_t speed)
{
    if (!valid_speed(speed))
        return tty_result(-EINVAL);
    term->c_cflag = (term->c_cflag & ~(CBAUD_MASK << INPUT_SPEED_SHIFT)) |
                    (speed << INPUT_SPEED_SHIFT);
    return 0;
}

int cfsetspeed(struct termios *term, speed_t speed)
{
    if (cfsetospeed(term, speed) < 0)
        return -1;
    return cfsetispeed(term, speed);
}

void cfmakeraw(struct termios *term)
{
    term->c_iflag &= ~(tcflag_t)(IGNBRK | BRKINT | PARMRK | ISTRIP | INLCR | IGNCR | ICRNL | IXON);
    term->c_oflag &= ~(tcflag_t)OPOST;
    term->c_lflag &= ~(tcflag_t)(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    term->c_cflag = (term->c_cflag & ~(tcflag_t)(CSIZE | PARENB)) | CS8;
    term->c_cc[VMIN] = 1;
    term->c_cc[VTIME] = 0;
}
