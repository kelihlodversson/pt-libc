#include <features.h>

#ifdef __PTLIBC_NATIVE_THREADS
#include <errno.h>
#include "thread_internal.h"

static int valid_clock(clockid_t clock)
{
    return clock == CLOCK_REALTIME || clock == CLOCK_MONOTONIC;
}

static int make_deadline(const struct timespec *time, ptos_timespec64 *deadline)
{
    if (!time || time->tv_nsec < 0 || time->tv_nsec >= 1000000000L)
        return EINVAL;
    *deadline = (ptos_timespec64){time->tv_sec, time->tv_nsec, 0};
    return 0;
}

int pthread_mutexattr_init(pthread_mutexattr_t *attr)
{
    *attr = PTHREAD_MUTEX_DEFAULT;
    return 0;
}

int pthread_mutexattr_destroy(pthread_mutexattr_t *attr)
{
    (void)attr;
    return 0;
}

int pthread_mutexattr_settype(pthread_mutexattr_t *attr, int type)
{
    if (type != PTHREAD_MUTEX_NORMAL && type != PTHREAD_MUTEX_RECURSIVE &&
        type != PTHREAD_MUTEX_ERRORCHECK)
        return EINVAL;
    *attr = type;
    return 0;
}

int pthread_mutex_init(pthread_mutex_t *mutex, const pthread_mutexattr_t *attr)
{
    *mutex = (pthread_mutex_t)PTHREAD_MUTEX_INITIALIZER;
    if (attr)
        mutex->type = *attr;
    return 0;
}

int pthread_mutex_destroy(pthread_mutex_t *mutex)
{
    return thread_load(&mutex->state) ? EBUSY : 0;
}

static int mutex_lock(pthread_mutex_t *mutex, clockid_t clock, const ptos_timespec64 *deadline,
                      int try_only)
{
    uintptr_t self = (uintptr_t)pthread_self();
    uint32_t previous = 0;
    int error;

    if (mutex->type != PTHREAD_MUTEX_NORMAL &&
        thread_load((const uint32_t *)&mutex->owner) == self) {
        if (mutex->type == PTHREAD_MUTEX_ERRORCHECK)
            return try_only ? EBUSY : EDEADLK;
        if (mutex->depth == UINT32_MAX)
            return EAGAIN;
        mutex->depth++;
        return 0;
    }
    error = try_only ? (thread_cas(&mutex->state, &previous, 1) ? 0 : EBUSY)
                     : __ptos_lock_timed(&mutex->state, clock, deadline);
    if (!error) {
        mutex->depth = 1;
        thread_exchange((uint32_t *)&mutex->owner, self);
    }
    return error;
}

int pthread_mutex_lock(pthread_mutex_t *mutex)
{
    return mutex_lock(mutex, CLOCK_MONOTONIC, NULL, 0);
}

int pthread_mutex_trylock(pthread_mutex_t *mutex)
{
    return mutex_lock(mutex, CLOCK_MONOTONIC, NULL, 1);
}

int pthread_mutex_clocklock(pthread_mutex_t *mutex, clockid_t clock, const struct timespec *time)
{
    ptos_timespec64 deadline;
    int error = valid_clock(clock) ? make_deadline(time, &deadline) : EINVAL;
    return error ? error : mutex_lock(mutex, clock, &deadline, 0);
}

int pthread_mutex_timedlock(pthread_mutex_t *mutex, const struct timespec *time)
{
    return pthread_mutex_clocklock(mutex, CLOCK_REALTIME, time);
}

int pthread_mutex_unlock(pthread_mutex_t *mutex)
{
    if (thread_load((const uint32_t *)&mutex->owner) != (uintptr_t)pthread_self())
        return EPERM;
    if (!--mutex->depth) {
        thread_exchange((uint32_t *)&mutex->owner, 0);
        __ptos_unlock(&mutex->state);
    }
    return 0;
}

int pthread_condattr_init(pthread_condattr_t *attr)
{
    *attr = CLOCK_REALTIME;
    return 0;
}

int pthread_condattr_destroy(pthread_condattr_t *attr)
{
    (void)attr;
    return 0;
}

int pthread_condattr_setclock(pthread_condattr_t *attr, clockid_t clock)
{
    if (!valid_clock(clock))
        return EINVAL;
    *attr = clock;
    return 0;
}

int pthread_cond_init(pthread_cond_t *cond, const pthread_condattr_t *attr)
{
    *cond = (pthread_cond_t){0, attr ? *attr : CLOCK_REALTIME};
    return 0;
}

int pthread_cond_destroy(pthread_cond_t *cond)
{
    (void)cond;
    return 0;
}

static int cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex, clockid_t clock,
                     const ptos_timespec64 *deadline)
{
    uint32_t generation = thread_load(&cond->generation);
    int error = pthread_mutex_unlock(mutex);
    long result;

    if (error)
        return error;
    do
        result = Pwaitword(&cond->generation, generation, deadline, clock);
    while (result == -EINTR);
    error = pthread_mutex_lock(mutex);
    if (error)
        return error;
    return result < 0 && result != -EAGAIN ? -result : 0;
}

int pthread_cond_wait(pthread_cond_t *cond, pthread_mutex_t *mutex)
{
    return cond_wait(cond, mutex, cond->clock, NULL);
}

int pthread_cond_clockwait(pthread_cond_t *cond, pthread_mutex_t *mutex, clockid_t clock,
                           const struct timespec *time)
{
    ptos_timespec64 deadline;
    int error = valid_clock(clock) ? make_deadline(time, &deadline) : EINVAL;
    return error ? error : cond_wait(cond, mutex, clock, &deadline);
}

int pthread_cond_timedwait(pthread_cond_t *cond, pthread_mutex_t *mutex, const struct timespec *time)
{
    return pthread_cond_clockwait(cond, mutex, cond->clock, time);
}

static int cond_notify(pthread_cond_t *cond, uint32_t count)
{
    long result;

    thread_add(&cond->generation, 1);
    result = Pwakeword(&cond->generation, count);
    return result < 0 && result != -ENOSYS ? -result : 0;
}

int pthread_cond_signal(pthread_cond_t *cond)
{
    return cond_notify(cond, 1);
}

int pthread_cond_broadcast(pthread_cond_t *cond)
{
    return cond_notify(cond, INT32_MAX);
}

#endif
