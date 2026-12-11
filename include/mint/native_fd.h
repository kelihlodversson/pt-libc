/* Native pTOS file descriptors and GEMDOS opcodes. */
#ifndef _MINT_NATIVE_FD_H
#define _MINT_NATIVE_FD_H

#include <stdint.h>

typedef int32_t gemdos_fd_t;

#if defined(__ptos__) && !defined(PTLIBC_LEGACY_GEMDOS_FDS)
#define MINT_NATIVE_FDS 1
typedef gemdos_fd_t mint_socket_fd_t;
#else
#define MINT_NATIVE_FDS 0
typedef int16_t mint_socket_fd_t;
#endif

#define GEMDOS_FOPEN32  0x1a0
#define GEMDOS_FCLOSE32 0x1a1
#define GEMDOS_FREAD32  0x1a2
#define GEMDOS_FPIPE32  0x1a3
#define GEMDOS_FCREATE32 0x1a4
#define GEMDOS_FWRITE32  0x1a5
#define GEMDOS_FSEEK32   0x1a6
#define GEMDOS_FDUP32    0x1a7
#define GEMDOS_FFORCE32  0x1a8
#define GEMDOS_FCNTL32   0x1a9
#define GEMDOS_FDATIME32 0x1aa
#define GEMDOS_FSYNC32   0x1ab
#define GEMDOS_FSOCKET32      0x1b0
#define GEMDOS_FSOCKETPAIR32  0x1b1
#define GEMDOS_FACCEPT32      0x1b2
#define GEMDOS_FCONNECT32     0x1b3
#define GEMDOS_FBIND32        0x1b4
#define GEMDOS_FLISTEN32      0x1b5
#define GEMDOS_FRECVMSG32     0x1b6
#define GEMDOS_FSENDMSG32     0x1b7
#define GEMDOS_FRECVFROM32    0x1b8
#define GEMDOS_FSENDTO32      0x1b9
#define GEMDOS_FSETSOCKOPT32  0x1ba
#define GEMDOS_FGETSOCKOPT32  0x1bb
#define GEMDOS_FGETPEERNAME32 0x1bc
#define GEMDOS_FGETSOCKNAME32 0x1bd
#define GEMDOS_FSHUTDOWN32    0x1be

#endif
