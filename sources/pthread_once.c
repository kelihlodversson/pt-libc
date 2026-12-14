#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include <errno.h>
#include "thread_internal.h"

/* C++ exceptions through the init callback must let another caller retry. */
static void reset_once(pthread_once_t **guard)
{
    if (*guard) {
        thread_exchange(*guard, 0);
        (void)Pwakeword(*guard, INT32_MAX);
    }
}

int pthread_once(pthread_once_t *once, void (*init)(void))
{
    for (;;) {
        uint32_t state = 0;
        long result;

        if (thread_cas(once, &state, 1)) {
            pthread_once_t *guard __attribute__((cleanup(reset_once))) = once;
            init();
            thread_exchange(once, 2);
            guard = NULL;
            (void)Pwakeword(once, INT32_MAX);
            return 0;
        }
        if (state == 2)
            return 0;
        result = Pwaitword(once, 1, NULL, CLOCK_MONOTONIC);
        if (result < 0 && result != -EAGAIN && result != -EINTR)
            return -result;
    }
}
#endif
