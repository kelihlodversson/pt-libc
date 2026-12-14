#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include <errno.h>
#include <sched.h>
#include <stdlib.h>
#include "thread_internal.h"

#define DEFAULT_STACK_SIZE (64UL * 1024UL)
#define PTOS_CLONE_VM 1u
#define PTOS_CLONE_SAME_PROCESS 2u

/* The native m68k Pclone callback always takes its argument on the stack. */
#if defined(__m68k__) && defined(__FASTCALL__)
typedef void (__attribute__((__cdecl__)) *ptos_thread_entry)(void *);
#else
typedef void (*ptos_thread_entry)(void *);
#endif

struct thread_clone_args {
    uint32_t flags;
    ptos_thread_entry entry;
    void *argument, *stack;
    uint32_t stack_size;
    void *thread_pointer;
    int32_t *child_tid, *child_pid;
};

static struct __ptos_thread initial_thread;
static pthread_t threads = &initial_thread;
static pthread_t reap_head, reap_tail, reaper;
static unsigned int workers;
static int initial_exiting;
static uint32_t thread_lock __attribute__((aligned(4)));
static uint32_t reap_generation __attribute__((aligned(4)));
int __ptos_threads_started;

static void lock_threads(void)
{
    (void)__ptos_lock_timed(&thread_lock, CLOCK_MONOTONIC, NULL);
}

static void unlock_threads(void)
{
    __ptos_unlock(&thread_lock);
}

pthread_t __ptos_current_thread(void)
{
    pthread_t thread = __ptos_tls_thread();
    return thread ? thread : &initial_thread;
}

pthread_t pthread_self(void)
{
    return __ptos_current_thread();
}

int pthread_equal(pthread_t left, pthread_t right)
{
    return left == right;
}

int sched_yield(void)
{
    long result = Syield();
    if (result >= 0)
        return 0;
    errno = -result;
    return -1;
}

int pthread_attr_init(pthread_attr_t *attr)
{
    *attr = (pthread_attr_t){DEFAULT_STACK_SIZE, PTHREAD_CREATE_JOINABLE};
    return 0;
}

int pthread_attr_destroy(pthread_attr_t *attr)
{
    (void)attr;
    return 0;
}

int pthread_attr_setdetachstate(pthread_attr_t *attr, int state)
{
    if (state != PTHREAD_CREATE_JOINABLE && state != PTHREAD_CREATE_DETACHED)
        return EINVAL;
    attr->detach_state = state;
    return 0;
}

int pthread_attr_setstacksize(pthread_attr_t *attr, size_t size)
{
    if (size < PTHREAD_STACK_MIN || size > INT32_MAX - 16)
        return EINVAL;
    attr->stack_size = size;
    return 0;
}

static void destroy_thread(pthread_t thread)
{
    free(thread->stack_allocation);
    free(thread->tls_allocation);
    free(thread);
}

static void unlink_thread(pthread_t thread)
{
    pthread_t *link;

    for (link = &threads; *link != thread; link = &(*link)->next)
        ;
    *link = thread->next;
}

static void queue_reap(pthread_t thread)
{
    if (reap_tail)
        reap_tail->reap_next = thread;
    else
        reap_head = thread;
    reap_tail = thread;
    thread_add(&reap_generation, 1);
    (void)Pwakeword(&reap_generation, 1);
}

#if defined(__m68k__) && defined(__FASTCALL__)
__attribute__((__cdecl__))
#endif
static void thread_entry(void *arg)
{
    pthread_t thread = arg;
    pthread_exit(thread->entry(thread->argument));
}

static int create_thread(pthread_t *out, size_t size, int detached, int is_reaper,
                         void *(*entry)(void *), void *argument)
{
    pthread_t thread;
    struct thread_clone_args clone;
    long result;
    int error;

    if (size < PTHREAD_STACK_MIN || size > INT32_MAX - 16 || !entry)
        return EINVAL;
    if (!initial_thread.thread_pointer) {
        error = __ptos_tls_start(NULL, 0, 0);
        if (error || !initial_thread.thread_pointer)
            return error ? error : ENOSYS;
    }
    thread = calloc(1, sizeof(*thread));
    if (!thread)
        return ENOMEM;
    thread->stack_allocation = malloc(size + 16);
    error = thread->stack_allocation ? __ptos_allocate_tls(thread) : ENOMEM;
    if (error) {
        destroy_thread(thread);
        return error;
    }
    thread->detached = detached;
    thread->is_reaper = is_reaper;
    thread->entry = entry;
    thread->argument = argument;
    clone = (struct thread_clone_args){
        .flags = PTOS_CLONE_VM | PTOS_CLONE_SAME_PROCESS,
        .entry = thread_entry, .argument = thread,
        .stack = (void *)(((uintptr_t)thread->stack_allocation + 15) & ~(uintptr_t)15),
        .stack_size = size & ~(size_t)15,
        .thread_pointer = thread->thread_pointer,
        .child_tid = &thread->tid,
    };
    lock_threads();
    thread->next = threads;
    threads = thread;
    if (!is_reaper)
        ++workers;
    __ptos_threads_started = 1;
    unlock_threads();

    result = Pclone(&clone, sizeof(clone));
    if (result < 0) {
        lock_threads();
        unlink_thread(thread);
        if (!is_reaper)
            --workers;
        unlock_threads();
        destroy_thread(thread);
        return -result;
    }
    *out = thread;
    return 0;
}

static void *reap_threads(void *argument)
{
    (void)argument;
    for (;;) {
        pthread_t thread;
        uint32_t generation;
        long result;
        int finish;

        lock_threads();
        thread = reap_head;
        generation = thread_load(&reap_generation);
        finish = !thread && initial_exiting && !workers;
        if (thread) {
            reap_head = thread->reap_next;
            if (!reap_head)
                reap_tail = NULL;
        }
        unlock_threads();
        if (finish)
            exit(0);
        if (!thread) {
            (void)Pwaitword(&reap_generation, generation, NULL, CLOCK_MONOTONIC);
            continue;
        }
        result = Pthjoin(thread->tid, NULL);
        /* A fault can discard the completion after the execution stopped. */
        if (result == 0 || result == -ESRCH) {
            lock_threads();
            unlink_thread(thread);
            unlock_threads();
            destroy_thread(thread);
        }
    }
    __builtin_unreachable();
}

static int ensure_reaper(void)
{
    static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
    int error = pthread_mutex_lock(&lock);

    if (error)
        return error;
    if (!reaper)
        error = create_thread(&reaper, DEFAULT_STACK_SIZE, 0, 1, reap_threads, NULL);
    pthread_mutex_unlock(&lock);
    return error;
}

int pthread_create(pthread_t *out, const pthread_attr_t *attr,
                   void *(*entry)(void *), void *argument)
{
    int detached = attr && attr->detach_state == PTHREAD_CREATE_DETACHED;
    int error = detached ? ensure_reaper() : 0;

    if (error)
        return error;
    return create_thread(out, attr ? attr->stack_size : DEFAULT_STACK_SIZE,
                         detached, 0, entry, argument);
}

int pthread_join(pthread_t thread, void **result)
{
    long status;

    if (thread == pthread_self())
        return EDEADLK;
    if (!thread || thread == &initial_thread)
        return ESRCH;
    lock_threads();
    if (thread->detached || thread->claimed) {
        unlock_threads();
        return EINVAL;
    }
    thread->claimed = 1;
    unlock_threads();
    status = Pthjoin(thread->tid, NULL);
    lock_threads();
    if (status < 0 && status != -ESRCH) {
        thread->claimed = 0;
        unlock_threads();
        return -status;
    }
    if (result)
        *result = thread->result;
    unlink_thread(thread);
    unlock_threads();
    destroy_thread(thread);
    return status < 0 ? -status : 0;
}

int pthread_detach(pthread_t thread)
{
    int error;

    if (!thread || thread == &initial_thread)
        return ESRCH;
    error = ensure_reaper();
    if (error)
        return error;
    lock_threads();
    if (thread->detached || thread->claimed) {
        unlock_threads();
        return EINVAL;
    }
    thread->detached = 1;
    if (thread->finished)
        queue_reap(thread);
    unlock_threads();
    return 0;
}

void pthread_exit(void *result)
{
    pthread_t thread = pthread_self();

    __ptos_run_tls_destructors();
    __ptos_run_key_destructors(thread);
    lock_threads();
    thread->result = result;
    thread->finished = 1;
    if (thread == &initial_thread)
        initial_exiting = 1;
    else if (!thread->is_reaper)
        --workers;
    if (thread->detached)
        queue_reap(thread);
    else if (initial_exiting && !workers) {
        thread_add(&reap_generation, 1);
        (void)Pwakeword(&reap_generation, 1);
    }
    unlock_threads();
    Pterm(0);
    __builtin_unreachable();
}
#endif
