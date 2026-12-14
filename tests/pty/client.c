#include <errno.h>
#include <fcntl.h>
#include <mint/mintbind.h>
#include <mint/osbind.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>

#define REQUIRE(condition, message) do { \
    if (!(condition)) { (void)Cconws("POSIX PTY failed: " message "\r\n"); return 1; } \
} while (0)

int main(void)
{
    __ptos_fd_t master, slave;
    char name[32], terminal[32], buffer[2];
    struct termios term;
    struct winsize size = { 41, 96, 0, 0 };

    REQUIRE(isatty(1), "classic console detection");
    master = posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK | O_CLOEXEC);
    REQUIRE(master >= 0, "open ptmx");
    REQUIRE(Fcntl(master, 0, F_GETFD) == FD_CLOEXEC, "close-on-exec");
    REQUIRE(isatty(master) && grantpt(master) == 0 && ptsname_r(master, name, sizeof(name)) == 0,
            "validate master and discover slave");
    REQUIRE(lseek(master, 0, SEEK_CUR) == -1 && errno == ESPIPE, "PTY seeks report ESPIPE");
    REQUIRE(open(name, O_RDWR | O_NOCTTY | O_NONBLOCK) < 0 && errno == EACCES, "slave starts locked");
    REQUIRE(unlockpt(master) == 0, "unlock slave");
    slave = open(name, O_RDWR | O_NOCTTY | O_NONBLOCK);
    REQUIRE(slave >= 0 && isatty(slave), "open slave without consuming input");
    REQUIRE(ttyname_r(slave, terminal, sizeof(terminal)) == 0 && !strcmp(terminal, name), "slave ttyname");
    REQUIRE(ttyname_r(master, terminal, sizeof(terminal)) == 0 && !strcmp(terminal, "V:/dev/ptmx"), "master ttyname");
    REQUIRE(tcgetattr(slave, &term) == 0 && (term.c_lflag & ICANON), "canonical defaults");
    cfmakeraw(&term);
    REQUIRE(cfsetspeed(&term, B9600) == 0 && tcsetattr(slave, TCSANOW, &term) == 0 &&
            tcgetattr(master, &term) == 0 && cfgetospeed(&term) == B9600, "termios round trip");
    REQUIRE(tcsetwinsize(slave, &size) == 0 && ioctl(master, TIOCGWINSZ, &size) == 0 &&
            size.ws_row == 41 && size.ws_col == 96, "window size round trip");
    REQUIRE(write(master, "a", 1) == 1 && read(slave, buffer, sizeof(buffer)) == 1 && buffer[0] == 'a',
            "master to slave I/O");
    REQUIRE(write(slave, "b", 1) == 1 && read(master, buffer, sizeof(buffer)) == 1 && buffer[0] == 'b',
            "slave to master I/O");
    REQUIRE(tcdrain(slave) == 0 && tcsendbreak(slave, 0) == 0, "drain and virtual break");
    REQUIRE(write(master, "c", 1) == 1 && write(slave, "d", 1) == 1 && tcflush(master, TCIFLUSH) == 0 &&
            read(master, buffer, sizeof(buffer)) == -1 && errno == EAGAIN &&
            read(slave, buffer, sizeof(buffer)) == 1 && buffer[0] == 'c', "flush master input only");
    REQUIRE(close(master) == 0 && read(slave, buffer, sizeof(buffer)) == 0 &&
            ttyname_r(slave, terminal, sizeof(terminal)) == ENOENT && close(slave) == 0, "hangup and stale name");
    (void)Cconws("POSIX PTY client: PASS\r\n");
    return 0;
}
