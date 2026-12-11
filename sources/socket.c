#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <errno.h>
#include <mint/mintbind.h>
#include <mint/socket.h>
#include <sys/socket.h>
#include "lib.h"

#define RIGHTS_MAX MINT_SOCKET_RIGHTS_MAX

typedef struct {
    struct mint_msghdr mint;
    int32_t result_flags;
} socket_message;

typedef char socket_message_abi_size[sizeof(struct mint_msghdr) == 24 ? 1 : -1];
typedef char socket_iovec_abi_size[sizeof(struct iovec) == 8 ? 1 : -1];

static long socket_result(long result)
{
    if (result >= 0)
        return result;
    __set_errno(-result);
    return -1;
}

__ptos_fd_t socket(int domain, int type, int protocol)
{
    return socket_result(Fsocket(domain, type, protocol));
}

int socketpair(int domain, int type, int protocol, __ptos_fd_t pair[2])
{
    mint_socket_fd_t native_pair[2];
    long result;

    if (!pair)
        return socket_result(-EFAULT);
    result = Fsocketpair(domain, type, protocol, native_pair);
    if (result >= 0) {
        pair[0] = native_pair[0];
        pair[1] = native_pair[1];
    }
    return socket_result(result);
}

int bind(__ptos_fd_t fd, const struct sockaddr *name, socklen_t len)
{
    return socket_result(Fbind(fd, name, len));
}

int connect(__ptos_fd_t fd, const struct sockaddr *name, socklen_t len)
{
    return socket_result(Fconnect(fd, name, len));
}

int listen(__ptos_fd_t fd, int backlog)
{
    return socket_result(Flisten(fd, backlog));
}

__ptos_fd_t accept(__ptos_fd_t fd, struct sockaddr *name, socklen_t *len)
{
    return socket_result(Faccept(fd, name, len));
}

int getsockname(__ptos_fd_t fd, struct sockaddr *name, socklen_t *len)
{
    return socket_result(Fgetsockname(fd, name, len));
}

int getpeername(__ptos_fd_t fd, struct sockaddr *name, socklen_t *len)
{
    return socket_result(Fgetpeername(fd, name, len));
}

int shutdown(__ptos_fd_t fd, int how)
{
    return socket_result(Fshutdown(fd, how));
}

int getsockopt(__ptos_fd_t fd, int level, int name, void *val, socklen_t *len)
{
    /* SOL_SOCKET is unsigned even when built with 16-bit int. */
    return socket_result(Fgetsockopt(fd, (uint16_t)level, name, val, len));
}

int setsockopt(__ptos_fd_t fd, int level, int name, const void *val, socklen_t len)
{
    return socket_result(Fsetsockopt(fd, (uint16_t)level, name, val, len));
}

ssize_t sendto(__ptos_fd_t fd, const void *buf, size_t len, long flags,
               const struct sockaddr *name, socklen_t namelen)
{
    if (len > INT32_MAX)
        return socket_result(-EINVAL);
    return socket_result(Fsendto(fd, buf, len, flags, name, namelen));
}

ssize_t recvfrom(__ptos_fd_t fd, void *buf, size_t len, long flags,
                 struct sockaddr *name, socklen_t *namelen)
{
    if (len > INT32_MAX)
        return socket_result(-EINVAL);
    return socket_result(Frecvfrom(fd, buf, len, flags, name, namelen));
}

ssize_t send(__ptos_fd_t fd, const void *buf, size_t len, long flags)
{
    return sendto(fd, buf, len, flags, NULL, 0);
}

ssize_t recv(__ptos_fd_t fd, void *buf, size_t len, long flags)
{
    return recvfrom(fd, buf, len, flags, NULL, NULL);
}

struct cmsghdr *__ptos_cmsg_nxthdr(const struct msghdr *msg, const struct cmsghdr *cmsg)
{
    uintptr_t base = (uintptr_t)msg->msg_control, here = (uintptr_t)cmsg;
    size_t remaining, aligned;
    struct cmsghdr item;

    if (here < base || here - base > msg->msg_controllen)
        return NULL;
    remaining = msg->msg_controllen - (here - base);
    if (remaining < sizeof(item))
        return NULL;
    memcpy(&item, cmsg, sizeof(item));
    if (item.cmsg_len < CMSG_LEN(0) || item.cmsg_len > remaining ||
        item.cmsg_len > SIZE_MAX - (sizeof(size_t) - 1))
        return NULL;
    aligned = CMSG_ALIGN(item.cmsg_len);
    if (aligned > remaining || remaining - aligned < sizeof(item))
        return NULL;
    return (struct cmsghdr *)(here + aligned);
}

static long pack_rights(const struct msghdr *msg, mint_socket_fd_t *rights, size_t *count)
{
    const unsigned char *data = msg->msg_control;
    size_t remaining = msg->msg_controllen;

    *count = 0;
    while (remaining) {
        struct cmsghdr item;
        size_t bytes, i;
        __ptos_fd_t fd;

        if (remaining < CMSG_LEN(0))
            return -EINVAL;
        memcpy(&item, data, sizeof(item));
        if (item.cmsg_len < CMSG_LEN(0) || item.cmsg_len > remaining ||
            item.cmsg_len > SIZE_MAX - (sizeof(size_t) - 1))
            return -EINVAL;
        if ((uint16_t)item.cmsg_level != SOL_SOCKET || item.cmsg_type != SCM_RIGHTS)
            return -EOPNOTSUPP;
        bytes = item.cmsg_len - CMSG_LEN(0);
        if (!bytes || bytes % sizeof(fd))
            return -EINVAL;
        if (bytes / sizeof(fd) > RIGHTS_MAX - *count)
            return -EMSGSIZE;
        for (i = 0; i < bytes; i += sizeof(fd)) {
            memcpy(&fd, data + CMSG_LEN(0) + i, sizeof(fd));
            if (fd < 0 || (!MINT_NATIVE_FDS && (uint32_t)fd > INT16_MAX))
                return -EBADF;
            rights[(*count)++] = fd;
        }
        bytes = CMSG_ALIGN(item.cmsg_len);
        if (bytes >= remaining)
            break;
        data += bytes;
        remaining -= bytes;
    }
    return 0;
}

static struct mint_msghdr native_message(const struct msghdr *msg, mint_socket_fd_t *rights, size_t count)
{
    struct mint_msghdr native;

    native.msg_name = msg->msg_name;
    native.msg_namelen = msg->msg_namelen;
    native.msg_iov = msg->msg_iov;
    native.msg_iovlen = msg->msg_iovlen;
    native.msg_accrights = count ? rights : NULL;
    native.msg_accrightslen = count * sizeof(*rights);
    return native;
}

ssize_t sendmsg(__ptos_fd_t fd, const struct msghdr *msg, long flags)
{
    struct mint_msghdr native;
    mint_socket_fd_t rights[RIGHTS_MAX];
    size_t count;
    long result;

    if (!msg || (msg->msg_controllen && !msg->msg_control))
        return socket_result(-EFAULT);
    result = pack_rights(msg, rights, &count);
    if (result < 0)
        return socket_result(result);
    native = native_message(msg, rights, count);
    return socket_result(Fsendmsg(fd, &native, flags | (count ? MINT_MSG_RIGHTS : 0)));
}

ssize_t recvmsg(__ptos_fd_t fd, struct msghdr *msg, long flags)
{
    socket_message native;
    mint_socket_fd_t rights[RIGHTS_MAX];
    size_t count = 0, i;
    long result;

    if (!msg || (msg->msg_controllen && !msg->msg_control))
        return socket_result(-EFAULT);
    if (msg->msg_controllen >= CMSG_LEN(sizeof(__ptos_fd_t))) {
        count = (msg->msg_controllen - CMSG_LEN(0)) / sizeof(__ptos_fd_t);
        if (count > RIGHTS_MAX)
            count = RIGHTS_MAX;
    }
    native.mint = native_message(msg, rights, count);
    native.result_flags = 0;
    result = Frecvmsg(fd, &native, flags | MINT_MSG_RESULT | (count ? MINT_MSG_RIGHTS : 0));
    if (result < 0)
        return socket_result(result);
    msg->msg_namelen = native.mint.msg_namelen;
    msg->msg_flags = native.result_flags;
    count = native.mint.msg_accrightslen / sizeof(*rights);
    if (count) {
        unsigned char *out = msg->msg_control;
        struct cmsghdr item = { CMSG_LEN(count * sizeof(__ptos_fd_t)), SOL_SOCKET, SCM_RIGHTS };
        size_t padded = CMSG_SPACE(count * sizeof(__ptos_fd_t));

        msg->msg_controllen = padded <= msg->msg_controllen ? padded : item.cmsg_len;
        memset(out, 0, msg->msg_controllen);
        memcpy(out, &item, sizeof(item));
        for (i = 0; i < count; i++) {
            __ptos_fd_t value = rights[i];

            memcpy(out + CMSG_LEN(0) + i * sizeof(value), &value, sizeof(value));
        }
    } else {
        msg->msg_controllen = 0;
    }
    return result;
}
