/* definitions needed in malloc.c and realloc.c */

#define MALLOC_DEBUG 0
#if MALLOC_DEBUG
#include <mint/arch/nf_ops.h>
#endif

struct mem_chunk
{
	unsigned long valid;
#define VAL_FREE  0xf4ee0abcL
#define VAL_ALLOC 0xa11c0abcL
#define VAL_SBRK  0xb04d0abcUL

	struct mem_chunk *next;
	struct mem_chunk *prev;
	unsigned long size;
	/* unsigned long alloc_size; */
};

#define MALLOC_ALIGNMENT 4
#define ALLOC_EXTRA ((sizeof(struct mem_chunk) + MALLOC_ALIGNMENT - 1) & ~(MALLOC_ALIGNMENT - 1))

#define SBRK_EXTRA ((sizeof(struct mem_chunk) + sizeof(size_t) + (MALLOC_ALIGNMENT - 1)) & ~(MALLOC_ALIGNMENT - 1))
#define SBRK_SIZE(ch) (*(size_t *)((char *)(ch) + sizeof(*(ch))))

/* linked list of free blocks */
extern struct mem_chunk _mchunk_free_list;

void __mallocChunkSize(size_t siz);


#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include "thread_internal.h"
extern uint32_t __ptos_heap_lock;
static inline void lock_heap(void)
{
    if (__ptos_threads_started)
        (void)__ptos_lock_timed(&__ptos_heap_lock, CLOCK_MONOTONIC, NULL);
}
static inline void unlock_heap(void)
{
    /* A creator can enable locking while a previously single-threaded
     * allocation was on the CPU only after that allocation returns. */
    if (__ptos_threads_started)
        __ptos_unlock(&__ptos_heap_lock);
}
#else
static inline void lock_heap(void) {}
static inline void unlock_heap(void) {}
#endif
