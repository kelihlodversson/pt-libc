#ifndef _MINT_HOSTED_RUNTIME_H
#define _MINT_HOSTED_RUNTIME_H 1

#include <stdint.h>

#define GEMDOS_FFSTAT64_32 0x1ac
#define GEMDOS_TCLOCK_GETTIME64 0x1c0
#define GEMDOS_PWAITWORD 0x1c1
#define GEMDOS_PWAKEWORD 0x1c2
#define GEMDOS_PSETTHREADPTR 0x1c3
#define GEMDOS_PGETTHREADPTR 0x1c4

#define PTOS_CLONE_VM 1u
#define PTOS_CLONE_SAME_PROCESS 2u

typedef struct __attribute__((packed, aligned(2))) {
    int64_t seconds;
    uint32_t nanoseconds;
} ptos_stat_time;

typedef struct __attribute__((packed, aligned(2))) {
    int64_t device;
    uint32_t inode, mode, links, uid, gid;
    int64_t special_device;
    ptos_stat_time access, modification, change;
    int64_t size, blocks;
    uint32_t block_size, flags, generation;
    int32_t reserved[7];
} ptos_stat64;

typedef struct {
    int64_t seconds;
    uint32_t nanoseconds, reserved;
} ptos_timespec64;

/* The native m68k Pclone callback always takes its argument on the stack. */
#if defined(__m68k__) && defined(__FASTCALL__)
typedef void (__attribute__((__cdecl__)) *ptos_thread_entry)(void *);
#else
typedef void (*ptos_thread_entry)(void *);
#endif

struct ptos_clone_args {
    uint32_t flags;
    ptos_thread_entry entry;
    void *argument, *stack;
    uint32_t stack_size;
    void *thread_pointer;
    int32_t *child_tid, *child_pid;
};

#endif
