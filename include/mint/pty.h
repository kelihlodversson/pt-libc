/* Native GEMDOS PTY and terminal control numbers. */
#ifndef _MINT_PTY_H
#define _MINT_PTY_H 1

#include <stdint.h>

#define PTOS_TCGETS     0x5401
#define PTOS_TCSETS     0x5402
#define PTOS_TCSETSW    0x5403
#define PTOS_TCSETSF    0x5404
#define PTOS_TCSBRK     0x5409
#define PTOS_TCFLSH     0x540b
#define PTOS_TIOCGWINSZ 0x5413
#define PTOS_TIOCSWINSZ 0x5414
#define PTOS_TIOCGPTN   0x5430
#define PTOS_TIOCSPTLCK 0x5431
#define PTOS_TIOCGPTLCK 0x5439
#define PTOS_TIOCGPTINFO 0x5470

#define PTOS_PTY_MASTER 1u

struct ptos_pty_info {
    uint32_t number;
    uint32_t flags;
};

#endif
