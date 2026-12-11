#ifndef PT_LIBC_SYS_SOCKET_H
#define PT_LIBC_SYS_SOCKET_H

#include <stdint.h>
#include <sys/types.h>
#include <sys/uio.h>

typedef uint16_t sa_family_t;
typedef uint32_t socklen_t;

#define AF_UNSPEC 0
#define AF_UNIX   1
#define AF_LOCAL  AF_UNIX
#define AF_INET   2
#define PF_UNSPEC AF_UNSPEC
#define PF_UNIX   AF_UNIX
#define PF_LOCAL  AF_LOCAL
#define PF_INET   AF_INET

#define SOCK_STREAM    1
#define SOCK_DGRAM     2
#define SOCK_RAW       3
#define SOCK_RDM       4
#define SOCK_SEQPACKET 5

#define SOL_SOCKET   0xffff
#define SO_TYPE      3
#define SO_ERROR     4
#define SO_SNDBUF    7
#define SO_RCVBUF    8
#define SO_PEERCRED  17
#define SO_ACCEPTCONN 30
#define SCM_RIGHTS   1

#define SHUT_RD   0
#define SHUT_WR   1
#define SHUT_RDWR 2

#define MSG_OOB       0x0001
#define MSG_PEEK      0x0002
#define MSG_DONTROUTE 0x0004
#define MSG_EOR       0x0008
#define MSG_TRUNC     0x0010
#define MSG_CTRUNC    0x0020
#define MSG_WAITALL   0x0040
#define MSG_DONTWAIT  0x0080
#define MSG_NOSIGNAL  0x4000
#define MSG_CMSG_CLOEXEC 0x40000000L

struct sockaddr {
    sa_family_t sa_family;
    char sa_data[14];
};

struct ucred {
    int32_t pid, uid, gid;
};

struct msghdr {
    void *msg_name;
    socklen_t msg_namelen;
    struct iovec *msg_iov;
    int32_t msg_iovlen;
    void *msg_control;
    socklen_t msg_controllen;
    int32_t msg_flags;
};

struct cmsghdr {
    size_t cmsg_len;
    int cmsg_level, cmsg_type;
};

#define CMSG_ALIGN(n) (((n) + sizeof(size_t) - 1) & ~(sizeof(size_t) - 1))
#define CMSG_LEN(n) (CMSG_ALIGN(sizeof(struct cmsghdr)) + (n))
#define CMSG_SPACE(n) CMSG_LEN(CMSG_ALIGN(n))
#define CMSG_DATA(c) ((unsigned char *)(c) + CMSG_LEN(0))
#define CMSG_FIRSTHDR(m) ((m)->msg_controllen >= sizeof(struct cmsghdr) ? \
                        (struct cmsghdr *)(m)->msg_control : (struct cmsghdr *)0)

#ifdef __cplusplus
extern "C" {
#endif

struct cmsghdr *__ptos_cmsg_nxthdr(const struct msghdr *, const struct cmsghdr *);
#define CMSG_NXTHDR(m, c) __ptos_cmsg_nxthdr(m, c)

__ptos_fd_t socket(int, int, int);
int socketpair(int, int, int, __ptos_fd_t [2]);
int bind(__ptos_fd_t, const struct sockaddr *, socklen_t);
int connect(__ptos_fd_t, const struct sockaddr *, socklen_t);
int listen(__ptos_fd_t, int);
__ptos_fd_t accept(__ptos_fd_t, struct sockaddr *, socklen_t *);
int shutdown(__ptos_fd_t, int);
int getsockname(__ptos_fd_t, struct sockaddr *, socklen_t *);
int getpeername(__ptos_fd_t, struct sockaddr *, socklen_t *);
int getsockopt(__ptos_fd_t, int, int, void *, socklen_t *);
int setsockopt(__ptos_fd_t, int, int, const void *, socklen_t);
ssize_t send(__ptos_fd_t, const void *, size_t, long);
ssize_t recv(__ptos_fd_t, void *, size_t, long);
ssize_t sendto(__ptos_fd_t, const void *, size_t, long, const struct sockaddr *, socklen_t);
ssize_t recvfrom(__ptos_fd_t, void *, size_t, long, struct sockaddr *, socklen_t *);
ssize_t sendmsg(__ptos_fd_t, const struct msghdr *, long);
ssize_t recvmsg(__ptos_fd_t, struct msghdr *, long);

#ifdef __cplusplus
}
#endif

#endif
