#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <mint/fopen.h>
#include <mint/mintbind.h>
#include <mint/osbind.h>

enum { MASTER = 70000, SLAVE = 80000, REGULAR = 90000 };
static short open_mode;
static int opens, closes, locked = 1, orphan, foreign_file;
static int drain_argument, flush_queue, last_settings;
static unsigned seeks;
static long cursor = 17;
static struct termios settings = { .c_cflag = B38400 | CS8 | CREAD };
static struct winsize window = { 24, 80, 320, 200 };

char *ultoa(unsigned long value, char *out, int base)
{
    assert(base == 10);
    sprintf(out, "%lu", value);
    return out;
}

long Fopen(const char *path, short mode)
{
    assert(!strcmp(path, "V:/dev/ptmx"));
    open_mode = mode;
    opens++;
    return foreign_file ? REGULAR : MASTER;
}

long Fclose(__ptos_fd_t fd)
{
    assert(fd == REGULAR);
    closes++;
    return 0;
}

long Fseek(long offset, __ptos_fd_t fd, short whence)
{
    if (fd == MASTER || fd == SLAVE)
        return -ESPIPE;
    assert(fd == 0 || fd == REGULAR);
    seeks++;
    if (fd == 0)
        return 0;
    if (whence == SEEK_SET)
        cursor = offset;
    return cursor;
}

long Fcntl(__ptos_fd_t fd, unsigned long argument, unsigned short command)
{
    void *data = (void *)(uintptr_t)argument;

    if (fd == REGULAR || fd == 0)
        return -ENOSYS;
    if (fd != MASTER && fd != SLAVE)
        return -EBADF;
    switch (command) {
    case PTOS_TIOCGPTN:
        if (fd == SLAVE)
            return -ENOSYS;
        *(uint32_t *)data = 173;
        return 0;
    case PTOS_TIOCGPTINFO:
        if (orphan && fd == SLAVE)
            return -ENOENT;
        *(struct ptos_pty_info *)data = (struct ptos_pty_info){ 173, fd == MASTER ? PTOS_PTY_MASTER : 0 };
        return 0;
    case PTOS_TIOCGPTLCK:
        *(int32_t *)data = locked;
        return 0;
    case PTOS_TIOCSPTLCK:
        locked = *(int32_t *)data != 0;
        return 0;
    case PTOS_TCGETS:
        *(struct termios *)data = settings;
        return 0;
    case PTOS_TCSETS:
    case PTOS_TCSETSW:
    case PTOS_TCSETSF:
        last_settings = command;
        settings = *(const struct termios *)data;
        return 0;
    case PTOS_TCFLSH:
        flush_queue = argument;
        return 0;
    case PTOS_TCSBRK:
        drain_argument = argument;
        return 0;
    case PTOS_TIOCGWINSZ:
        *(struct winsize *)data = window;
        return 0;
    case PTOS_TIOCSWINSZ:
        window = *(const struct winsize *)data;
        return 0;
    case FIONREAD:
        *(int32_t *)data = 2048;
        return 0;
    default:
        assert(!"unexpected terminal ioctl");
        return -ENOSYS;
    }
}

int main(void)
{
    char name[32] = "untouched";
    int scalar;
    unsigned int number;
    struct termios term;
    struct winsize size;

    assert(posix_openpt(O_RDONLY) == -1 && errno == EINVAL && !opens);
    assert(posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC) == MASTER);
    assert((open_mode & (O_ACCMODE | FO_NOINHERIT | O_NONBLOCK)) ==
           (O_RDWR | FO_NOINHERIT | O_NONBLOCK));
    assert(grantpt(MASTER) == 0 && locked);
    assert(unlockpt(MASTER) == 0 && !locked);
    assert(grantpt(SLAVE) == -1 && errno == ENOTTY);
    assert(ptsname_r(MASTER, name, 5) == ERANGE && !strcmp(name, "untouched"));
    assert(ptsname_r(MASTER, name, sizeof(name)) == 0 && !strcmp(name, "V:/dev/pts/173"));
    assert(!strcmp(ptsname(MASTER), name) && !strcmp(ttyname(SLAVE), name));
    assert(ttyname_r(MASTER, name, sizeof(name)) == 0 && !strcmp(name, "V:/dev/ptmx"));
    orphan = 1;
    assert(ttyname_r(SLAVE, name, sizeof(name)) == ENOENT);
    orphan = 0;

    foreign_file = 1;
    assert(posix_openpt(O_RDWR) == -1 && errno == ENOTTY && closes == 1);
    assert(isatty(MASTER) && isatty(SLAVE) && !seeks);
    assert(lseek(MASTER, 0, SEEK_CUR) == -1 && errno == ESPIPE);
    assert(lseek(SLAVE, 0, 999) == -1 && errno == EINVAL);
    assert(!isatty(-100) && errno == EBADF && !seeks);
    assert(isatty(0) && !isatty(REGULAR) && errno == ENOTTY && cursor == 17);
    assert(tcgetattr(SLAVE, &term) == 0 && cfgetospeed(&term) == B38400);
    assert(cfsetispeed(&term, B9600) == 0 && cfsetospeed(&term, B115200) == 0);
    assert(cfgetispeed(&term) == B9600 && cfgetospeed(&term) == B115200);
    assert(cfsetispeed(&term, B0) == 0 && cfgetispeed(&term) == B115200);
    assert(cfsetspeed(&term, 123) == -1 && errno == EINVAL && cfgetospeed(&term) == B115200);
    term.c_iflag |= ICRNL | IXON;
    term.c_lflag = ECHO | ICANON | ECHONL;
    term.c_oflag = OPOST;
    cfmakeraw(&term);
    assert(!term.c_iflag && !term.c_lflag && !term.c_oflag && term.c_cc[VMIN] == 1);
    assert(tcsetattr(SLAVE, TCSAFLUSH, &term) == 0 && last_settings == PTOS_TCSETSF);
    assert(tcsetattr(SLAVE, TCSADRAIN, &term) == 0 && last_settings == PTOS_TCSETSW);
    assert(tcsetattr(SLAVE, 99, &term) == -1 && errno == EINVAL);
    assert(tcflush(MASTER, TCIOFLUSH) == 0 && flush_queue == TCIOFLUSH);
    assert(tcdrain(SLAVE) == 0 && drain_argument == 1);
    assert(tcsendbreak(SLAVE, 0) == 0 && !drain_argument);

    assert(tcgetwinsize(MASTER, &size) == 0 && size.ws_row == 24);
    size.ws_row = 42;
    assert(ioctl(SLAVE, TIOCSWINSZ, &size) == 0 && window.ws_row == 42);
    assert(ioctl(MASTER, TIOCGPTN, &number) == 0 && number == 173);
    assert(ioctl(MASTER, TIOCGPTLCK, &scalar) == 0 && !scalar);
    scalar = 1;
    assert(ioctl(MASTER, TIOCSPTLCK, &scalar) == 0 && locked);
    assert(ioctl(SLAVE, FIONREAD, &scalar) == 0 && scalar == 2048);
    assert(ioctl(SLAVE, 0xffff) == -1 && errno == ENOTTY);
    puts("POSIX PTY allocation, terminal controls and classic isatty fallback: PASS");
    return 0;
}
