#ifndef __ASSEMBLER__
#include <features.h>
extern int errno;
#ifdef __PTLIBC_NATIVE_THREADS
#ifdef __cplusplus
extern "C" {
#endif
int *__errno_location(void);
#ifdef __cplusplus
}
#endif
#ifndef _PTOS_LEGACY_ERRNO
#define errno (*__errno_location())
#endif
#endif
#endif

#define EPERM  38
#define ESRCH  20
#define EDEADLK 22
#define EBUSY  2
#define EXDEV  48
#define EOVERFLOW 122
#define ENODEV  15
#define EINVAL  25
#define ENOMEM  39
#define EFAULT  40
#define EBADF   37
#define ENOTDIR 34
#define ENOENT  33
#define ENOSYS  32
#define ELOOP   80
#define EISDIR  24
#define EACCES  36
#define ENMFILES 49
#define EEXIST  85
#define ERANGE  88
#define EDOM    89
#define EMFILE 35
#define ESPIPE 6
#define EPIPE 81
#define ENOTTY 87
#define ENOSPC 91
#define EINTR 128
#define ENOTSOCK 300
#define EDESTADDRREQ 301
#define EMSGSIZE 302
#define EPROTOTYPE 303
#define ENOPROTOOPT 304
#define EPROTONOSUPPORT 305
#define ESOCKTNOSUPPORT 306
#define EOPNOTSUPP 307
#define EAFNOSUPPORT 309
#define EADDRINUSE 310
#define EISCONN 317
#define ENOTCONN 318
#define ESHUTDOWN 319
#define ECONNREFUSED 321
#define ETIMEDOUT 320
#define EALREADY 324
#define EINPROGRESS 325
#define EAGAIN 326
#define EWOULDBLOCK EAGAIN
