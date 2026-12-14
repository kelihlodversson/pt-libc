#ifndef PTOS_THREAD_INTERNAL_H
#define PTOS_THREAD_INTERNAL_H

#include <pthread.h>
#include <mint/mintbind.h>

typedef void (*thread_destructor)(void *);
typedef struct thread_dtor {
    struct thread_dtor *next;
    thread_destructor function;
    void *object;
} thread_dtor;

struct __ptos_thread {
    pthread_t next, reap_next;
    void *stack_allocation, *tls_allocation, *thread_pointer;
    void *(*entry)(void *);
    void *argument, *result;
    int32_t tid;
    int error;
    unsigned detached, finished, claimed, is_reaper;
    thread_dtor *destructors;
    struct {
        pthread_key_t key;
        void *value;
    } specific[PTHREAD_KEYS_MAX];
};

extern int __ptos_threads_started;
int __ptos_tls_start(const uint32_t *, uint32_t, uint32_t);
int __ptos_allocate_tls(pthread_t);
pthread_t __ptos_tls_thread(void);
pthread_t __ptos_current_thread(void);
void __ptos_run_tls_destructors(void);
void __ptos_run_key_destructors(pthread_t);
int __cxa_thread_atexit_impl(thread_destructor, void *, void *);
int __cxa_thread_atexit(thread_destructor, void *, void *);

int __ptos_lock_timed(uint32_t *, clockid_t, const ptos_timespec64 *);
void __ptos_unlock(uint32_t *);

static inline uint32_t thread_load(const volatile uint32_t *p)
{
#if defined(__m68k__)
    uint32_t value = *p;
    __asm__ volatile ("" ::: "memory");
    return value;
#else
    return __atomic_load_n(p, __ATOMIC_ACQUIRE);
#endif
}

static inline int thread_cas(volatile uint32_t *p, uint32_t *expected, uint32_t value)
{
#if defined(__m68k__)
    uint32_t previous = *expected;
    uint32_t actual = previous;

    /* Native threads require an MMU 68040. Classic single-thread programs
     * do not execute this instruction through the libc heap lock. */
    __asm__ volatile (".chip 68020\n\tcas.l %0,%2,%1\n\t"
                      : "+d"(actual), "+m"(*p) : "d"(value) : "cc", "memory");
    *expected = actual;
    return actual == previous;
#else
    return __atomic_compare_exchange_n(p, expected, value, 0, __ATOMIC_ACQ_REL,
                                       __ATOMIC_ACQUIRE);
#endif
}

static inline uint32_t thread_exchange(volatile uint32_t *p, uint32_t value)
{
    uint32_t previous = thread_load(p);
    while (!thread_cas(p, &previous, value))
        ;
    return previous;
}

static inline void thread_add(volatile uint32_t *p, uint32_t value)
{
    uint32_t previous = thread_load(p);
    while (!thread_cas(p, &previous, previous + value))
        ;
}

#endif
