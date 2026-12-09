#ifndef __ASSEMBLER__
extern int errno;
#endif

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
#define EPIPE 81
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
#define EAGAIN 326
#define EWOULDBLOCK EAGAIN
