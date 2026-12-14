#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include <errno.h>
#include "thread_internal.h"

/* 0 is unlocked, 1 is uncontended, 2 requires a wake on release. */
int __ptos_lock_timed(uint32_t *word, clockid_t clock, const ptos_timespec64 *deadline)
{
    uint32_t previous = 0;

    if (thread_cas(word, &previous, 1))
        return 0;
    for (;;) {
        long result;

        if (thread_exchange(word, 2) == 0)
            return 0;
        result = Pwaitword(word, 2, deadline, clock);
        if (result < 0 && result != -EAGAIN && result != -EINTR)
            return -result;
    }
}

void __ptos_unlock(uint32_t *word)
{
    if (thread_exchange(word, 0) == 2)
        (void)Pwakeword(word, 1);
}

#endif
