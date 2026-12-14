#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#define _PTOS_LEGACY_ERRNO
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include "thread_internal.h"

static const void *tls_image;
static size_t tls_filesz, tls_memsz, tls_align = 16;
static uintptr_t tls_skew;
static int tls_started;

static uintptr_t align_up(uintptr_t value, size_t align)
{
    return (value + align - 1) & ~(uintptr_t)(align - 1);
}

int __ptos_allocate_tls(pthread_t thread)
{
    size_t alignment = tls_align < 16 ? 16 : tls_align;
    size_t space = tls_memsz;
    size_t overhead;
    unsigned char *template;
    uintptr_t tp;
    void *allocation;

#if defined(__m68k__)
    const size_t bias = 0x7000;
#else
    const size_t bias = 0;
#endif

    if (alignment > (SIZE_MAX - bias - 16) / 2)
        return EOVERFLOW;
    overhead = alignment * 2 + bias + 16;
    if (space > SIZE_MAX - overhead)
        return EOVERFLOW;
#if defined(__x86_64__)
    /* Local-exec offsets are relative to the ELF TLS extent rounded to
     * p_align. Align the TCB separately so its placement cannot change them. */
    space = align_up(space + tls_skew, tls_align);
    if (space > SIZE_MAX - overhead)
        return EOVERFLOW;
#endif
    allocation = calloc(1, space + overhead);
    if (!allocation)
        return ENOMEM;

#if defined(__x86_64__)
    tp = align_up((uintptr_t)allocation + space, alignment);
    template = (void *)(tp - space + tls_skew);
    *(uintptr_t *)tp = tp; /* x32 local-exec code can load the self pointer from FS:0. */
#elif defined(__arm__)
    tp = align_up((uintptr_t)allocation + 16, alignment);
    template = (void *)(tp + align_up(8, tls_align));
#elif defined(__m68k__)
    template = (void *)(align_up((uintptr_t)allocation + 16, alignment) + tls_skew);
    tp = (uintptr_t)template + bias; /* GNU m68k TLS local-exec bias. */
#else
    free(allocation);
    return ENOSYS;
#endif
#if defined(__m68k__)
    memcpy(template - sizeof(thread), &thread, sizeof(thread));
#else
    ((pthread_t *)tp)[1] = thread;
#endif
    if (tls_filesz)
        memcpy(template, tls_image, tls_filesz);
    thread->thread_pointer = (void *)tp;
    thread->tls_allocation = allocation;
    return 0;
}

/* Called by the static CRT or by ld.so before constructors. A program
 * with no PT_TLS may still create threads and use per-thread libc state. */
int __ptos_tls_start(const uint32_t *phdr, uint32_t count, uint32_t bias)
{
    pthread_t initial;
    uint32_t i;
    int error;
    long result;

    if (tls_started)
        return 0;
    for (i = 0; i < count; i++, phdr += 8) {
        if (phdr[0] != 7)
            continue;
        tls_filesz = phdr[4];
        tls_memsz = phdr[5];
        tls_align = phdr[7] ? phdr[7] : 1;
        if (tls_filesz > tls_memsz || (tls_align & (tls_align - 1)) ||
            phdr[2] > UINT32_MAX - bias || tls_filesz > UINT32_MAX - phdr[2] - bias)
            return EINVAL;
        tls_image = (const void *)(uintptr_t)(phdr[2] + bias);
        tls_skew = phdr[2] & (tls_align - 1);
        break;
    }

    if (count && i == count)
        return 0; /* A program without PT_TLS binds lazily on pthread_create. */

    initial = __ptos_current_thread();
    error = __ptos_allocate_tls(initial);
    if (error)
        return error;
    result = Psetthreadptr(initial->thread_pointer);
    if (result < 0) {
        free(initial->tls_allocation);
        initial->thread_pointer = initial->tls_allocation = NULL;
        /* Classic and pre-TLS kernels still run executables without PT_TLS. */
        return i == count && result == -ENOSYS ? 0 : -result;
    }
    initial->error = errno;
    tls_started = 1;
    return 0;
}

pthread_t __ptos_tls_thread(void)
{
    void *tp = NULL;
    pthread_t thread;

    if (!tls_started || Pgetthreadptr(&tp) < 0 || !tp)
        return NULL;
#if defined(__m68k__)
    memcpy(&thread, (char *)tp - 0x7000 - sizeof(thread), sizeof(thread));
#else
    thread = ((pthread_t *)tp)[1];
#endif
    return thread;
}

int *__errno_location(void)
{
    pthread_t thread = __ptos_tls_thread();
    return thread ? &thread->error : &errno;
}

#if defined(__arm__)
void *__aeabi_read_tp(void);
void *__aeabi_read_tp(void)
{
    void *tp;
    __asm__ volatile ("mrc p15,0,%0,c13,c0,3" : "=r"(tp));
    return tp;
}
#endif

int __cxa_thread_atexit_impl(thread_destructor function, void *object, void *dso)
{
    pthread_t thread = __ptos_current_thread();
    thread_dtor *dtor = malloc(sizeof(*dtor));

    /* Native DSOs remain mapped through process finalization. */
    (void)dso;
    if (!dtor)
        return -1;
    *dtor = (thread_dtor){thread->destructors, function, object};
    thread->destructors = dtor;
    return 0;
}

__attribute__((weak)) int __cxa_thread_atexit(thread_destructor function, void *object, void *dso)
{
    return __cxa_thread_atexit_impl(function, object, dso);
}

void __ptos_run_tls_destructors(void)
{
    pthread_t thread = __ptos_current_thread();

    while (thread->destructors) {
        thread_dtor *dtor = thread->destructors;
        thread->destructors = dtor->next;
        dtor->function(dtor->object);
        free(dtor);
    }
}
#endif
