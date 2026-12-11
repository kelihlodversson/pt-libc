#ifndef PT_LIBC_MINT_SOCKET_H
#define PT_LIBC_MINT_SOCKET_H

#include <stdint.h>
#include <sys/uio.h>
#include <mint/native_fd.h>

/* Raw GEMDOS Fsendmsg/Frecvmsg frame. The first six fields match FreeMiNT.
 * GEMDOS address lengths and iovec counts are LONGs, even on m68k -mshort. */
struct mint_msghdr {
    void *msg_name;
    int32_t msg_namelen;
    struct iovec *msg_iov;
    int32_t msg_iovlen;
    void *msg_accrights;
    int32_t msg_accrightslen;
};

/* pTOS socket extensions. Without MINT_MSG_RIGHTS the raw calls ignore
 * msg_accrights, as on FreeMiNT. With it, the data contains mint_socket_fd_t values. */
#define MINT_MSG_RIGHTS 0x10000000L
#define MINT_MSG_RESULT 0x20000000L  /* one additional output LONG follows the header */
#define MINT_MSG_CMSG_CLOEXEC 0x40000000L
#define MINT_SOCKET_RIGHTS_MAX 16

#endif
